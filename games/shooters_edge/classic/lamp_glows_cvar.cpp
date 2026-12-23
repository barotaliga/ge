// The lamp glows' setting (lamp_glows_cvar.hpp).
//
// ge:summary Registers r_lamp_glows for a game that offers it
// ge:keywords r_lamp_glows lamp-glow add_lamp_glows_cvar
// ge:skill variables classic
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#include "shooters_edge/classic/lamp_glows_cvar.hpp"

#include "shooters_edge/classic/classic_mode.hpp"

namespace ge::classic {

void add_lamp_glows_cvar(console::Cvars& v, bool& on) {
  classic_mode(v.bind({.name = "r_lamp_glows",
                       .fallback = "0",
                       .flags = console::kArchive,
                       .help = "Torches, lamps and lit panels have a soft glow in their own "
                               "colour. Walls, shut doors and anyone standing in front hide it.",
                       .kind = console::CvarKind::boolean,
                       .values = "0: none (the default); 1: the lamps you can see glow",
                       .related = "r_flares r_glow r_bloom"},
                      &on));
}

}  // namespace ge::classic
