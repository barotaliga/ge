// THE COLLISION SETS THE KIT CARRIES (collision.hpp): Quake's, Quake II's and Quake III Arena's
// slide, step, ground check and trace rules, each one set by its game's id and by its number (the
// form a server setting and a wire carry: 1, 2, 3). A game's own move runs its body over its own
// set; a server may hand a body another game's (classic remix's `cr_physics`), and a shooter of
// its own picks whichever suits it.
//
// What differs, set by set:
//
// | | Quake (`q1`) | Quake II (`q2`) | Quake III Arena (`q3`) |
// | --- | --- | --- | --- |
// | A velocity turned along a plane | exactly along it; a part under 0.1 dropped | 1% off it; a
// part under 0.1 dropped | 0.1% off it | | The slide turns | the velocity it set out with, along
// the first plane that frees it | the velocity it has, plane after plane | the velocity it has
// along each plane entered, never against the ground or the way it set out | | Gravity in the air |
// before the slide | before the slide | through it, the move made at the mean | | Steps | on the
// ground, in water, flying; the farther of the two tries | everywhere, the air too; the farther try
// unless it lands on a steep plane | where the slide met something, never under water; while rising
// only off near, flat ground | | The ground | a unit under the feet, the player set down on it;
// never while rising over 180 | a quarter unit; never while rising over 180 | a quarter unit;
// thrown off when leaving it at over 10; a steep plane kept to slide along | | A box traced through
// brushes | stops 1/32 short | stops 1/32 short | stops 1/8 short, held about its middle |
//
// ge:summary The classic games' collision sets by id: Quake's, Quake II's, Quake III Arena's
// ge:keywords collision-set q1 q2 q3 collision_set q1_collision q2_collision q3_collision
// ge:keywords collision_by_number collision_number q3_clip_velocity cr_physics remix
// ge:keywords slide step ground trace-rules
// ge:skill shooter move
// ge:test tests/classic_collision_sets_test.cpp
#pragma once

#include <string_view>

#include "shooter/collision.hpp"

namespace ge::shooter {

// Quake's (slide.cpp), Quake II's (collide_q2.cpp) and Quake III Arena's (collide_q3.cpp).
const CollisionSet& q1_collision();
const CollisionSet& q2_collision();
const CollisionSet& q3_collision();

// The set of the game `id` ("q1", "q2", "q3"), or null.
inline const CollisionSet* collision_set(std::string_view id) {
  if (id == "q1") return &q1_collision();
  if (id == "q2") return &q2_collision();
  if (id == "q3") return &q3_collision();
  return nullptr;
}

// The set by its number (1 Quake's, 2 Quake II's, 3 Quake III Arena's), or null; and a set's
// number, 0 for null or a set that is none of the three.
inline const CollisionSet* collision_by_number(int number) {
  switch (number) {
    case 1:
      return &q1_collision();
    case 2:
      return &q2_collision();
    case 3:
      return &q3_collision();
    default:
      return nullptr;
  }
}
inline int collision_number(const CollisionSet* set) {
  for (int n = 1; n <= 3; ++n)
    if (collision_by_number(n) == set) return n;
  return 0;
}

// Quake III Arena's turn of a velocity along a plane (collide_q3.cpp), which its body uses too:
// the part along `normal` taken out, times `overbounce` when it runs into the plane and divided
// by it when it leaves, so the result always points a little off the plane.
Vec3f q3_clip_velocity(Vec3f in, Vec3f normal, float overbounce);

}  // namespace ge::shooter
