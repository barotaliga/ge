// A HARD LANDING'S DIP, for any classic game whose view sinks when its player lands: the eye goes
// down to the fall's depth and comes back up, and the weapon in the eye's own hands goes a share
// further down on top of it.
//
// - THE SHAPE (`LandDip`): the depth is reached evenly over `sink_ms` (at once when 0) and given
//   back evenly over `rise_ms`; before the landing and after both it is nothing.
// - THE DEPTH is the game's, by how far its player fell (units, below 0).
// - THE HELD WEAPON adds `held_share` of the eye's dip (`held_land_dip`), so it is seen to sink
//   in the view.
//
// A game keeps its own shape and depths beside its view (Quake III Arena's: q3/defs/q3_held.hpp's
// `kQ3LandDip`, `q3_fall_dip`); a game whose view never sinks on landing uses none.
//
// ge:summary A hard landing's dip of the eye and the held weapon: the shape any classic game sets
// ge:keywords land_dip landing-dip land-change fall-dip held_land_dip view-sink hard-landing
// ge:skill classic shooter
// ge:test tests/classic_land_dip_test.cpp
#pragma once

#include <cstdint>

namespace ge::classic {

struct LandDip {
  int32_t sink_ms = 0;   // down to the depth over this
  int32_t rise_ms = 0;   // then back up over this
  float held_share = 0;  // what the held weapon adds, of the eye's dip
};

// How far up the eye stands `since_ms` after a landing `depth` deep (units; below 0 while it dips).
inline float land_dip(const LandDip& shape, float depth, int32_t since_ms) {
  if (since_ms < 0 || since_ms >= shape.sink_ms + shape.rise_ms) return 0.0f;
  if (since_ms < shape.sink_ms) return depth * float(since_ms) / float(shape.sink_ms);
  return depth * (1.0f - float(since_ms - shape.sink_ms) / float(shape.rise_ms));
}

// What the held weapon adds to the eye's dip at the same moment.
inline float held_land_dip(const LandDip& shape, float depth, int32_t since_ms) {
  return shape.held_share * land_dip(shape, depth, since_ms);
}

}  // namespace ge::classic
