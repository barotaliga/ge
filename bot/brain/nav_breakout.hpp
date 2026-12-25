// BOXED IN: LONGER DROPS AND JUMPS OUT. The graph's own jumps are tried only `NavSettings::reach`
// (224) across, from an edge to an edge or up onto a step's rise, so a ledge whose way down is a
// long fall onto a floor far below, or a run off a balcony across a hall, is missing from it. A
// bot whose plan finds nothing left to reach (no step, no monster, no place to explore) while the
// map is not done is boxed in by the graph, not by the map: `nav_break_out` looks for the way out
// then, once, and adds what it proves.
//
// For each unreached floor node (`reached` zero; off movers, rides and lava, not a swim node) the
// nearest reached one across within `across`, the landing at most `up` higher and `down` lower;
// the unreached nodes so paired are taken nearest first, none within `spread` of one taken, at most
// `tries`. Each pair is proven by `prove_link` as a walk off the edge toward the landing
// (`NavKind::drop`, the pilot's own way of flying a drop), then as a run's jump; the first proof
// that comes down standing on an unreached floor node (within 24 across and a step up or down) is
// a link from the reached node to that one, costing its flight and `cost_s`.
//
// `nav_append_links` puts the links into the graph WITHOUT moving any other link: each node that
// gets one has its run copied to the graph's end and the new links after it, so a link index the
// plan or the pilot holds stays good (`nav_add_links` packs the runs and renumbers every link).
//
// Deterministic: node order, the move's own queries. It allocates; it runs once in a while.
//
// ge:summary Boxed in by the graph: longer drops and jumps out, added without renumbering
// ge:keywords boxed-in break-out long-drop long-jump nav_break_out nav_append_links prove_link
// ge:keywords nothing-reachable way-out unreached-floor
// ge:skill shooterbots bots
// ge:test tests/shooterbots_nav_breakout_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "shooterbots/nav.hpp"

#include "shooterbots/kit.hpp"

namespace ge::shooterbots {

struct NavBreakoutSettings {
  float across = 640;   // a landing at most this far across from the reached node, units
  float up = 40;        // and at most this higher
  float down = 900;     // and at most this lower
  float spread = 96;    // no two landings tried within this of each other, units
  int tries = 32;       // the landings tried
  float cost_s = 0.5f;  // a link costs its flight and this
  // Landings tried before the rest, nearest first: the plan's steps out of reach (e1m8's button
  // on a ledge only its low gravity's jumps reach), each with its own `wanted_tries`.
  std::span<const int32_t> wanted;
  int wanted_tries = 8;
};

struct NavBreakout {
  int32_t reached = 0, unreached = 0;  // the usable floor nodes each side
  int32_t tried = 0, proofs = 0;       // the landings tried and the proofs flown
  int32_t wanted_tried = 0;            // of them, toward a wanted node
  std::vector<NavExtraLink> links;     // the links proven (not yet in the graph)
  float nearest = -1;                  // the nearest unreached floor across from a reached one
  Vec3f nearest_from, nearest_to;      // and where
};

// `avoid` (one byte a node, empty none) marks landings never taken (a trap no way on foot leaves).
// `clear`, when given, is asked of each stretch of a proof's flight (from, to) and a proof any
// stretch of which it refuses is no way out: the proofs leave the movers out, so a shut door
// between two floors 64 apart was flown through (hipend), and the live world says it is shut.
NavBreakout nav_break_out(const MoveWorld& world, const MoveSettings& move, const NavGraph& g,
                          std::span<const uint8_t> reached, std::span<const uint8_t> avoid = {},
                          const std::function<bool(Vec3f, Vec3f)>& clear = {},
                          const NavBreakoutSettings& set = {});

// Adds `extra` to the graph, every existing link left at its index (above).
void nav_append_links(NavGraph& g, std::span<const NavExtraLink> extra);

// WADING: slime to the ankles takes four points a second, to the waist twice that, and a person
// boxed in by it walks through (e2m7: down among the sunk steps of a slime pit, whose button lies
// across it). The walks and drops from a clean floor down into `shallow` harm, read before
// `nav_close_harm` cuts them.
std::vector<NavExtraLink> nav_wade_links(const NavGraph& g, std::span<const uint8_t> harm,
                                         std::span<const uint8_t> shallow);
// Opens them: when one leaves a `reached` node, the shallow nodes' harm is taken off the graph
// (`NavGraph::waded` marks them) and every such step in is added, a little dear. Returns how many
// links were added; 0 when none leaves there or they are open already.
int64_t nav_wade(NavGraph& g, std::span<const NavExtraLink> steps_in,
                 std::span<const uint8_t> shallow, std::span<const uint8_t> reached);

}  // namespace ge::shooterbots
