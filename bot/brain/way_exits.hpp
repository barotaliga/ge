// The way through's exits kept shut (way_through.hpp): a route that runs into a level change's box
// on its way somewhere else ends the map early (base3's exit back to base2 lies across a hall he
// crosses for its keys), so every link into an exit's box is shut to his routes until that exit is
// the step he is on.
//
// ge:summary Exits shut to his routes: links into a level change's box until it is the step
// ge:keywords way_exit_links way_fall_exits way_shut_exits exit changelevel trigger crossing
// ge:keywords early-exit shaft way_ride_triggers ride
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_companion_test.cpp
#pragma once

#include <vector>

#include "bot/brain/way_through.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

// The links whose line runs into an exit step's box from outside it (a standing player's box at
// each end and along the way), kept as `w.exit_links` (way_init, once the steps are made). A link
// out of a box (he starts in base2's car up to base1) is not one: leaving it changes nothing.
void way_exit_links(WayThrough& w, const NavGraph& g);

// An exit that hangs over a drop (base2's, in mid-air down a shaft): no node is in its box, and the
// nearest one beside it may be through a wall (base2's was in a pool next door). A fall he reaches
// (`reach`, from where he starts) that passes through its box makes where it lands the exit's node.
void way_fall_exits(WayThrough& w, const NavGraph& g, const ge::ai::Search& reach);

// A trigger in the air on a moving platform's way (mine4's, across the shaft its ore carts rise
// in): no node is in its box, and the nearest was where the cart is boarded, so he got off there.
// Ridden through: the stop the ride through it comes to is the step's node.
void way_ride_triggers(WayThrough& w, const NavGraph& g);

// The links into every exit but the step he is on (`w.step`), added to his routes' shut links.
void way_shut_exits(const WayThrough& w, const NavGraph& g, std::vector<NavExtraLink>& shut);

}  // namespace ge::shooterbots
