// THE EDGES OF A GUN AS GLASS (held_cloak.hpp). Glass is read by the thin lines of light its bevels
// catch. Our guns are built with bevels; the classic games' few flat faces have none, so as glass
// before a dark floor they were gone. `glass_edges` rounds each sharp edge over a twentieth of a
// map unit on each side.
//
// - A set drawn ONLY as glass (games/q3/client/q3_glass_guns.hpp) takes the strips as they are.
// - A set drawn SOLID too (Quake's own guns) must look as it did: `glass_edges_as_hands` marks the
//   strips as the hands holding the gun (`HeldModel::hand`), which a draw can leave out. These
//   models have no hands apart from the gun, so the mark is free; `ends_in_glass_edge` knows such
//   a model, and world_held.cpp draws its strips while the gun is any of the way to glass.
// - THE LIGHT THEY CATCH is the room's, which in a dark corner is none. So those guns, not ours,
//   take `kGlassEdgeLight` at the least (0: the room's alone).
//
// ge:summary Thin rounded strips along a classic gun's sharp edges, seen while it is clear glass
// ge:keywords glass_edges glass_edges_as_hands ends_in_glass_edge bevel crease edge-strips cloak
// ge:keywords glass_edge_light see-through held-weapon invisible ring lines-of-light
// ge:skill held-weapons
// ge:test tests/shooters_edge_glass_edges_test.cpp
#pragma once

#include <cstddef>
#include <span>

#include "shooters_edge/view/held_run.hpp"
#include "viewmodel/held.hpp"

namespace shooters_edge::client {

// A strip added along every edge of `gun` whose two sides meet at 35 degrees or more, in every
// frame.
void glass_edges(ge::viewmodel::HeldModel& gun);

// The strips added to every model of `set` that has no hands of its own, marked as hands; a model
// is left as it is where the set would come to weigh more than `bytes`.
void glass_edges_as_hands(std::span<ge::viewmodel::HeldModel> set, size_t bytes = view::kSetBytes);

// `glass_edges_as_hands` gave `m` strips.
bool ends_in_glass_edge(const ge::viewmodel::HeldModel& m);

// The least light a classic gun's edges catch once it is all glass (1: a floor lit as painted).
inline constexpr float kGlassEdgeLight = 1.0f;

// That for a gun `cloak` of the way to glass, faltering by `falter` (HeldDraw's). None while any
// of the gun is solid, which would be lit up by it.
float glass_edge_light(float cloak, float falter);

}  // namespace shooters_edge::client
