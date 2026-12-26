// ON TOP OF A THING THAT IS NO FLOOR OF THE GRAPH: a fan that stands still (mine1's, across its
// shaft), a box, a sill of the shaft's wall beside it. No way leads off it, and the brink guard
// sees only the drop beside it, so the nearest edge from which the fall comes down by a node is
// walked over.
//
// ge:summary The way off a still fan or a box a bot came down on, over its edge
// ge:keywords perch fan func_rotating wheel blade step-off stuck shaft perch_edge perch_keys
// ge:skill shooterbots bots
// ge:test tests/bot_perch_test.cpp
#pragma once

#include "bot/brain/bot_view.hpp"
#include "shooter/pmove.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

// Whether `me` stands on a thing that stands still, or a sill, with none of the graph's floor at
// his feet; `edge` is then the nearest point beside him, over which he falls to a node.
bool perch_edge(const BotView& s, const NavGraph& g, int me, shooter::Vec3f& edge);

// The keys of `cmd` turned to walk off it there; false when he is on no such perch.
bool perch_keys(const BotView& s, const NavGraph& g, int me, shooter::MoveCmd& cmd);

}  // namespace ge::shooterbots
