// QUAKE II'S MISSILES IN THE SHARED EFFECTS (the client's module table's `effects_missile`,
// client_module.hpp): an entity's effect bits read by its look
// (shooters_edge/games/q2/defs/q2_look.hpp) into the shared effects' missile: a rocket's and a
// grenade's smoke, a bolt, the BFG's ball, its spin, and the mission packs' marks.
//
// ge:summary Quake II's effect bits as the shared effects' missile: trails, bolts, spin, marks
// ge:keywords q2 missile trail rocket grenade bolt bfg spinning-lights q2_missile effects_missile
// ge:skill render shooter
// ge:test tests/shooters_edge_q2_world_fx_test.cpp
#pragma once

#include "shooters_edge/client/demos/demo_fx.hpp"

namespace shooters_edge::client {

// What an entity with these effect bits flies as (into `m`); false: no missile and no spin.
bool q2_missile(int effects, Missile& m);

}  // namespace shooters_edge::client
