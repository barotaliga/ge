// QUAKE III ARENA'S OWN SETTINGS: its layer of the window's cvars while it is the game loaded
// (client_module.hpp's `add_cvars`). Today the HUD's switches, under the game's own names, bound
// to its screen (q3_game_screen.hpp): what is drawn (`cg_draw2d`, `cg_drawstatus`,
// `cg_drawicons`, `cg_draw3dicons`, `cg_drawtimer`, `cg_drawfps`, `cg_drawattacker`,
// `cg_drawammowarning`, `cg_drawrewards`), the crosshair (`cg_drawcrosshair`, `cg_crosshairsize`,
// `cg_crosshairx`, `cg_crosshairy`, `cg_crosshairhealth`) and how long a centred message stays
// (`cg_centertime`). Every name is the game's own, so none meets another layer's.
//
// ge:summary Quake III Arena's own settings: the HUD's switches under the game's names
// ge:keywords q3 cvars add_q3_cvars cg_draw2d cg_drawstatus cg_drawicons cg_draw3dicons
// ge:keywords cg_drawtimer cg_drawfps cg_drawattacker cg_drawammowarning cg_drawrewards
// ge:keywords cg_drawcrosshair cg_crosshairsize cg_crosshairx cg_crosshairy
// ge:skill console shooter
// ge:test tests/shooters_edge_q3_game_screen_test.cpp
#pragma once

#include "console/console.hpp"
#include "shooters_edge/q3/client/q3_game_screen.hpp"

namespace shooters_edge::client {

struct GameBindings;
struct GameCvarValues;

// The HUD's switches on `v`, bound to `screen`'s.
void add_q3_hud_cvars(ge::console::Cvars& v, Q3GameScreen& screen);

// Quake III Arena's row's add_cvars.
void add_q3_cvars(ge::console::Console& c, GameCvarValues& v, const GameBindings& b);

}  // namespace shooters_edge::client
