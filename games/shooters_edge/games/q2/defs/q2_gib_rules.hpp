// QUAKE II'S GIBS AS DATA, AS ANY RULES THROW THEM: the pieces' models, which pieces a body comes
// apart into by who it was, and how each piece leaves the body. Header-only, so Quake II's server
// (q2_gibs.cpp, which states the rules) and Quake's campaign running Quake II's monsters
// (games/q1/server/rules_campaign_q2_deaths.cpp) throw alike; each moves its pieces its own way.
//
// ge:summary Quake II's gibs: the pieces a body throws by who it was, and each piece's throw
// ge:keywords q2 gibs gib pieces meat bone chest metal gear head skull throw cr_monsters remix
// ge:skill classic shooter
// ge:test tests/shooters_edge_q2_gibs_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_built.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string_view>

#include "shooter/vec.hpp"

namespace ge::classic::q2_gibs {

// The pieces, by their place in the models.
enum Piece : uint8_t { kMeat, kBone, kChest, kMetal, kGear, kHead, kSkull, kPieces };
inline constexpr const char* kPieceModels[kPieces] = {
    "models/objects/gibs/sm_meat/tris.md2", "models/objects/gibs/bone/tris.md2",
    "models/objects/gibs/chest/tris.md2",   "models/objects/gibs/sm_metal/tris.md2",
    "models/objects/gibs/gear/tris.md2",    "models/objects/gibs/head2/tris.md2",
    "models/objects/gibs/skull/tris.md2"};
inline constexpr const char* kTornApart = "misc/udeath.wav";

// Who was thrown apart: the pieces they leave.
enum class Set : uint8_t { player, corpse, flesh, soldier, small, tank, makron, wreck };

// The set a monster that looks like `looks_like` throws (flesh when it names none of the others).
constexpr Set set_of(std::string_view looks_like) {
  if (looks_like == "monster_soldier" || looks_like == "monster_soldier_light" ||
      looks_like == "monster_soldier_ss")
    return Set::soldier;
  if (looks_like == "monster_flipper" || looks_like == "monster_hover") return Set::small;
  if (looks_like == "monster_tank" || looks_like == "monster_tank_commander" ||
      looks_like == "monster_commander_body")
    return Set::tank;
  if (looks_like == "monster_makron") return Set::makron;
  if (looks_like == "monster_supertank" || looks_like == "monster_boss2" ||
      looks_like == "monster_jorg" || looks_like == "monster_carrier")
    return Set::wreck;
  return Set::flesh;
}

// `count` of a piece; metal bounces; a head leaves the body's middle and turns about its yaw alone.
struct Line {
  Piece piece = kMeat;
  int count = 0;
  bool metal = false, head = false;
};
struct Plan {
  Line lines[4] = {};
  int least_blow = 0;  // thrown as by a blow of this at least
};
constexpr Plan plan_of(Set set) {
  switch (set) {
    case Set::player:
      return {{{kMeat, 4}}, 0};
    case Set::corpse:
      return {{{kMeat, 4}, {kHead, 1, false, true}}, 0};
    case Set::flesh:
      return {{{kBone, 2}, {kMeat, 4}, {kHead, 1, false, true}}, 0};
    case Set::soldier:
      return {{{kMeat, 3}, {kChest, 1}, {kHead, 1, false, true}}, 0};
    case Set::small:
      return {{{kBone, 2}, {kMeat, 2}, {kMeat, 1, false, true}}, 0};
    case Set::tank:
      return {{{kMeat, 1}, {kMetal, 4, true}, {kChest, 1, true}, {kGear, 1, true, true}}, 0};
    case Set::makron:
      return {{{kMeat, 1}, {kMetal, 4, true}, {kGear, 1, true, true}}, 0};
    case Set::wreck:
      return {{{kMeat, 4}, {kMetal, 8, true}, {kChest, 1, true}, {kGear, 1, true, true}}, 500};
  }
  return plan_of(Set::flesh);
}

// A body coming apart: its box in the world, its velocity, the blow (points) that did it.
struct Body {
  ge::shooter::Vec3f lo, hi, velocity;
  int damage = 0;
};
struct Thrown {
  ge::shooter::Vec3f origin, velocity, spin;
  float lasts = 0;  // s
};

// The random throw a blow of `damage` gives: across ±100, up 200..300, × 0.7 under 50, else × 1.2.
// `uniform(lo, hi)` draws a number between the two.
template <class Uniform>
ge::shooter::Vec3f throw_of(int damage, Uniform&& uniform) {
  const float x = uniform(-100.0f, 100.0f);
  const float y = uniform(-100.0f, 100.0f);
  const float z = uniform(200.0f, 300.0f);
  return ge::shooter::Vec3f{x, y, z} * (damage < 50 ? 0.7f : 1.2f);
}

// One piece of a `line` as it leaves `b`.
template <class Uniform>
Thrown thrown(const Body& b, const Line& line, Uniform&& uniform) {
  using ge::shooter::Vec3f;
  Thrown t;
  const Vec3f mid = (b.lo + b.hi) * 0.5f, half = (b.hi - b.lo) * 0.5f;
  t.origin = mid;
  if (!line.head) {
    t.origin.x += uniform(-half.x, half.x);
    t.origin.y += uniform(-half.y, half.y);
    t.origin.z += uniform(-half.z, half.z);
  }
  Vec3f v = b.velocity + throw_of(b.damage, uniform) * (line.metal ? 1.0f : 0.5f);
  v.x = std::clamp(v.x, -300.0f, 300.0f);
  v.y = std::clamp(v.y, -300.0f, 300.0f);
  v.z = std::clamp(v.z, 200.0f, 500.0f);
  t.velocity = v;
  if (line.head) {
    t.spin.y = uniform(-600.0f, 600.0f);
  } else {
    t.spin.x = uniform(0.0f, 600.0f);
    t.spin.y = uniform(0.0f, 600.0f);
    t.spin.z = uniform(0.0f, 600.0f);
  }
  t.lasts = uniform(10.0f, 20.0f);
  return t;
}

// Every piece of a body of `set`: `put(piece, line, thrown)` for each, in order.
template <class Uniform, class Put>
void apart(Set set, Body b, Uniform&& uniform, Put&& put) {
  const Plan plan = plan_of(set);
  b.damage = std::max(b.damage, plan.least_blow);
  for (const Line& line : plan.lines)
    for (int k = 0; k < line.count; k++) put(line.piece, line, thrown(b, line, uniform));
}

}  // namespace ge::classic::q2_gibs
