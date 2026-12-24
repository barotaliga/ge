// THE LAMPS HELD TO THE PAINT. The lightmap a map came with is the one record of what its maker
// saw, and at a mood of 0 the lamps are lit by a guess at how strong each was. So the paint is not
// copied, it bounds them, corner by corner.
//
// LIGHT NO LAMP SAYS. A map's lights may give its lightmap in ways the scene has no lamp for: a
// texture that shines, a sun or a sky the compiler was told of, a lowest light everywhere, a lamp
// with a reach of its own. And the wall a lamp is set into sees none of it. Lit by the lamps alone
// such places are black. Where they give a corner less than the map painted there, the lightmap
// brings the rest: nothing is darker than it was.
//
// LIGHT THE MAP SAYS IS NOT THERE. A lamp's light here thins out by the square of the way: a ledge
// or a corner the map painted near black can come out many times brighter than it ever was, and a
// room loses its shade. `held_gain` turns the light down where it is far past the paint, and leaves
// alone what is lit within reason.
//
// ge:summary Holds the lamps to the lightmap where they are far under it (lost light) or far past it
// ge:keywords relight unsaid unexplained missing-light black-room lightmap lost-light minlight
// ge:keywords surface-light sunlight fallback held_gain too-bright washed-out dark-corner
// ge:skill render
// ge:test tests/relight_field_test.cpp
#pragma once

#include <array>
#include <span>
#include <vector>

namespace ge::relight {

// What a corner has of each, as sums over `weigh` samples: the lightmap's light and the field's.
struct Painted {
  std::vector<double> weigh;
  std::vector<std::array<double, 3>> want, ours;
};

// The light each corner lacks (0 where it lacks none). `open_sky`: the share of each corner's view
// that is a sky drawn by the hour, whose light is as it is drawn and never the paint's (empty: the
// sky is the map's own). The same bits every time.
std::vector<std::array<float, 3>> unsaid_light(const Painted& at, std::span<const float> open_sky);

// What each corner's light is multiplied by, 1 or less. `sky_lit`: the light the sky drawn by the
// hour gives each corner, which the paint never dims (empty: the sky is the map's own).
std::vector<float> held_gain(const Painted& at, std::span<const float> sky_lit);

}  // namespace ge::relight
