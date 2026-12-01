// QUAKE II'S OWN SETTINGS, its layer of the window's cvars (client/cvar_layers.hpp: `game:q2`,
// registered while it is the game loaded and taken away when another is): what each name it
// shares with the layers under it means in Quake II, its spellings of ours, its effect switches,
// its view, 2D, session and console log settings. Reached through Quake II's row of the client's
// module table (client_module.hpp's `add_cvars`).
//
// ge:summary Quake II's own settings: its layer of the window's cvars, names, spellings, switches
// ge:keywords q2 game-cvars cvar-layer game-q2 q2-crosshair add_q2 q2-fx-switches cl_gun hand
// ge:keywords cl_maxfps r_maxfps intensity gl_brightness ui_sortdemos menu_savegame
// ge:skill console shooter
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#pragma once

#include "console/console.hpp"
#include "shooters_edge/client/cvar_layers.hpp"

namespace shooters_edge::client {

// Quake II's layer on `c` over the values `v` and the window's structs `b` bind.
void add_q2_cvars(ge::console::Console& c, GameCvarValues& v, const GameBindings& b);

}  // namespace shooters_edge::client
