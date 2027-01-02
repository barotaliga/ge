// SHOTS THAT FIND THEIR HEIGHT. Nobody in this generation looks up or down: an aim goes straight
// ahead, and the first body that can be shot and shows over and under the edges between gives the
// shot its slope, the middle of the part that shows. A shot then flies at that slope until a wall
// or a body stops it. What the hit does is the game's.
//
// ge:summary Auto-aim along a path and to both sides of it, and a shot's flight to what it hits
// ge:keywords aim auto-aim autoaim slope shot hitscan bullet puff target window shoot line-attack
// ge:keywords aim_along aim_ahead shoot_along shothit
// ge:skill gen1
// ge:test tests/gen1_path_test.cpp
#pragma once

#include "gen1/level.hpp"

namespace ge::gen1 {

inline constexpr Fixed kAimRange = from_units(1024);
inline constexpr Turn kAimAside{1u << 26};  // 5.6 degrees

struct Aim {
  int target = kNone;
  Fixed slope;  // 0 with no target
  Turn facing;  // the way the target was found
};

Aim aim_along(Level& level, const Body& shooter, Turn facing, Fixed range);
// Ahead, then to the left, then to the right. With no target `facing` is the shooter's own.
Aim aim_ahead(Level& level, const Body& shooter);

struct ShotHit {
  int line = kNone, body = kNone;  // neither: it met nothing in its range, or open sky
  Fixed x, y, z;                   // where its mark goes: a little short of what it hit
};
// Lines that have a kind are told to the game (`LevelHooks::shot`) as the shot meets them.
ShotHit shoot_along(Level& level, Body& shooter, Turn facing, Fixed range, Fixed slope);

}  // namespace ge::gen1
