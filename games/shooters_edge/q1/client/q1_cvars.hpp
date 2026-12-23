// QUAKE'S OWN SETTINGS, its layer of the window's cvars (client/cvar_layers.hpp: `game:q1`,
// registered while it is the game loaded and taken away when another is). Every name it shares with
// the layers under it means there what it means in the game (its crosshair: 0 none, 1 its own +, 2
// a dot, as the engine's marks begin), so its crosshair numbers the engine's marks. Its spelling of
// the lens, `fov`, is one name in every game (90 in both); `cvar_reset` is `reset`, `viewalias` is
// `alias`. Its weapon's `r_viewmodel_size`, `r_viewmodeloffset` (its "right down forward" over
// r_viewmodel_x/y/z) and `r_viewmodel_lastfired` (a recording's weapon the one that last fired).
// Its `r_lerpframes` (the models' and the held weapon's frames blended) is `r_lerpmodels`. Its join
// settings are q1_net_cvars.hpp's. Reached through Quake's row of the client's module table
// (client_module.hpp's `add_cvars`).
//
// ge:summary Quake's own settings: its layer of the window's cvars, its spellings of ours, switches
// ge:keywords q1 qw game-cvars cvar-layer game-q1 add_q1_cvars r_shadows gl_flashblend cfg_nquake
// ge:keywords ambient_level ambient_fade s_level_sounds s_flames cl-color-number scr_consize scr_conalpha
// ge:keywords gl_consolefont r_drawparticles chase_active chase_back r_viewmodeloffset cl_bob
// ge:keywords crosshairsize crosshaircolor cl_crossx cl_hightrack mvd_autotrack cl_nopred
// ge:skill console shooter
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#pragma once

#include "console/console.hpp"
#include "shooters_edge/client/cvar_layers.hpp"
#include "shooters_edge/client/drawn_sounds.hpp"

namespace shooters_edge::client {

// Quake's layer on `c` over the values `v` and the window's structs `b` bind.
void add_q1_cvars(ge::console::Console& c, GameCvarValues& v, const GameBindings& b);

// What Quake asks of the drawn effects' sounds (client/drawn_sounds.hpp): their hums by its
// `s_flames`, off by default.
DrawnSwitches& q1_drawn_switches();

}  // namespace shooters_edge::client
