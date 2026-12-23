// THE LAMP GLOWS' SETTING (r_lamp_glows): off by default, and there only in a game whose own
// settings ask for it. The glows are every classic game's to have (client/lamp_glows.hpp); each
// game says whether its players get the setting, in its own `add_cvars`:
//
//   ge::classic::add_lamp_glows_cvar(c.cvars(), *b.lamp_glows);
//
// A game that asks also names its lamps (profiles::GlowLamps). Classic mode holds it off, and no
// quality level turns it on.
//
// ge:summary r_lamp_glows: the lamp glows' setting, registered by the games that offer it
// ge:keywords r_lamp_glows lamp-glow glow add_lamp_glows_cvar opt-in off-by-default per-game
// ge:skill variables classic
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#pragma once

#include "console/cvar.hpp"

namespace ge::classic {

void add_lamp_glows_cvar(console::Cvars& v, bool& on);

}  // namespace ge::classic
