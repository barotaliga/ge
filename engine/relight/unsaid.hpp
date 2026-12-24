// LIGHT NO LAMP SAYS. A map's lights may give its lightmap in ways the scene has no lamp for: a
// texture that shines, a sun or a sky the compiler was told of, a lowest light everywhere, a lamp
// with a reach of its own. Lit by its lamps alone such a room is black. Here each corner's light is
// held against the lightmap's: where the room about it has only a small part of what the map
// painted there, the lightmap brings the rest; where the lamps do light it, however much darker
// their shade is than the paint, nothing changes.
//
// ge:summary Finds the rooms whose painted light no lamp explains and what to light them with
// ge:keywords relight unsaid unexplained missing-light black-room lightmap lost-light minlight
// ge:keywords surface-light sunlight fallback
// ge:skill render
// ge:test tests/relight_field_test.cpp
#pragma once

#include <array>
#include <span>
#include <vector>

#include "relight/field.hpp"

namespace ge::relight {

// What a corner has of each, as sums over `weigh` samples: the lightmap's light and the field's.
struct Painted {
  std::vector<double> weigh;
  std::vector<std::array<double, 3>> want, ours;
};

// The light each corner lacks (0 where it lacks none). `open_sky`: the share of each corner's view
// that is a sky drawn by the hour, whose light is as it is drawn and never the paint's (empty: the
// sky is the map's own). The same bits every time.
std::vector<std::array<float, 3>> unsaid_light(std::span<const Node> nodes, const Painted& at,
                                               std::span<const float> open_sky);

}  // namespace ge::relight
