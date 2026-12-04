// A GAME'S RULES FOR HITTING A BODY WITH A BLAST, AS ONE SET. The collision set beside this
// (collision.hpp) says what a body does with the world; a hit set says what a blast does with a
// body: whom it reaches, how many points arrive, which lines must be clear of walls, and the push
// a blow gives. A game's rules take a set where they test a blast, their own by default, and a
// weapon brought from another game (classic remix's `cr_items`) brings its game's set, so it hits
// as it does at home.
//
// The three sets, by id and by number (1, 2, 3, the form a setting and a wire carry):
//
// | | Quake (`q1`) | Quake II (`q2`) | Quake III Arena (`q3`) |
// | --- | --- | --- | --- |
// | Reached when | the box's middle is within the radius | the box's nearest point is | the box's
// nearest point is, short of the rim | | Points | damage less half the distance to the box's middle
// | the same | damage less its share of the distance from the nearest point to the rim, whole
// points | | Seen along | the body's place, then 15 units to each side of it | the same | the
// box's middle, then 15 units to each side of it | | Pushed from | the blast toward the body's
// place | the same | the same, from 24 units lower | | Speed a point | 8 | 2.5; 8 on oneself |
// 5, counting 200 points at most |
//
// Quake's blasts name no radius of their own: theirs is the damage plus 40. A game's rules keep
// what is theirs alone (the armour's share, a blast halved on oneself, what a body weighs, a
// server's own scale of the push); the set is what goes with the WEAPON.
//
// A DIRECT HIT is the set's other half: the box a shot is tested against and how near to it a
// line stops.
//
// | | Quake | Quake II | Quake III Arena |
// | --- | --- | --- | --- |
// | A standing player's box | 32 wide, 24 under his place to 32 over | the same | 30 wide, the same
// height | | A ducked player's top | the body's own (nobody ducks there) | 4 over | 16 over |
// | A line stops | 1/32 short of the side it meets | the same | 1/8 short |
// | A line that ends short of a side | misses | misses | meets it when it ends within the 1/8 |
//
// A game's rules test their own weapons' shots their own way (their traces, held by their
// recorded matches); `shot_box` and `shot_meets` are how another game's rules test a weapon that
// brings this set, and `tests/shooter_hit_rules_test.cpp` holds them to the box and the stop each
// game's own trace has.
//
// Every function is pure and whole in floats, so a set gives the same answer in every game.
//
// ge:summary A game's rules for hitting a body as one set: a blast's reach, points, sight lines
// ge:summary and push, a shot's box and how near a line stops to it
// ge:keywords hit-rules hit-set blast radius-damage falloff sight-lines push knockback cr_items
// ge:keywords remix q1 q2 q3 hit_set hit_by_number blast_points blast_sight blast_push
// ge:keywords direct-hit hit-box shot_box shot_meets skin trace-margin ducked
// ge:skill shooter
// ge:test tests/shooter_hit_rules_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "shooter/vec.hpp"

namespace ge::shooter {

struct HitRules {
  std::string_view id;
  // Reach and falloff are measured to the box's middle (true) or to its nearest point.
  bool reach_to_middle = false;
  bool points_to_middle = false;
  // The points fall by `per_unit` a unit (0: evenly to nothing at the rim, in whole points).
  float per_unit = 0;
  bool rim_misses = false;  // a body exactly at the radius is out
  // Sight lines end at the body's place (false) or its box's middle, and 15 units round it.
  bool sight_to_middle = false;
  float sight_spread = 15;
  float push_lift = 0;     // the push starts this far under the blast
  float push_a_point = 0;  // units a second a point of the blow
  float push_own = 0;      // the same on the one who fired it
  float push_most = 0;     // points counted toward the push at most (0: all)
  float radius_over = -1;  // a blast with no radius has its damage plus this (below 0: never)
  // A direct hit: the box a shot meets about a standing player's place (half its width, how far
  // under and over the place), a ducked player's top (0: the body's own), how far short of a
  // side a line stops, and whether a line ending within that of a side meets it.
  float box_half = 16;
  float box_under = 24, box_over = 32;
  float box_ducked = 0;
  float skin = 0.03125f;
  bool skin_reaches = false;
};

inline constexpr HitRules kQ1Hits{.id = "q1",
                                  .reach_to_middle = true,
                                  .points_to_middle = true,
                                  .per_unit = 0.5f,
                                  .push_a_point = 8,
                                  .push_own = 8,
                                  .radius_over = 40};
inline constexpr HitRules kQ2Hits{.id = "q2",
                                  .points_to_middle = true,
                                  .per_unit = 0.5f,
                                  .push_a_point = 2.5f,
                                  .push_own = 8,
                                  .box_ducked = 4};
inline constexpr HitRules kQ3Hits{.id = "q3",
                                  .rim_misses = true,
                                  .sight_to_middle = true,
                                  .push_lift = 24,
                                  .push_a_point = 5,
                                  .push_own = 5,
                                  .push_most = 200,
                                  .box_half = 15,
                                  .box_ducked = 16,
                                  .skin = 0.125f,
                                  .skin_reaches = true};

// The set of the game `id`, or null; a set by its number, or null; a set's number, 0 for none.
constexpr const HitRules* hit_set(std::string_view id) {
  for (const HitRules* set : {&kQ1Hits, &kQ2Hits, &kQ3Hits})
    if (set->id == id) return set;
  return nullptr;
}
constexpr const HitRules* hit_by_number(int number) {
  return number == 1 ? &kQ1Hits : number == 2 ? &kQ2Hits : number == 3 ? &kQ3Hits : nullptr;
}
constexpr int hit_number(const HitRules* set) {
  return set == &kQ1Hits ? 1 : set == &kQ2Hits ? 2 : set == &kQ3Hits ? 3 : 0;
}

// A body as a blast meets it: where it stands, its box in the world and the box's middle (given,
// not worked out here, so each game's own arithmetic for it holds to the bit).
struct HitBody {
  Vec3f place;
  Vec3f low, high;
  Vec3f middle;
};
inline HitBody hit_body(Vec3f place, Vec3f low, Vec3f high) {
  return {place, low, high, (low + high) * 0.5f};
}

namespace hit_detail {
inline float to_middle(Vec3f at, const HitBody& b) { return length(at - b.middle); }
inline float to_box(Vec3f at, const HitBody& b) {
  Vec3f gap;
  for (int axis = 0; axis < 3; ++axis) {
    const float in = at[axis] < b.low[axis]    ? b.low[axis]
                     : at[axis] > b.high[axis] ? b.high[axis]
                                               : at[axis];
    gap[axis] = at[axis] - in;
  }
  return length(gap);
}
}  // namespace hit_detail

// The radius a blast of `damage` has under `rules` when it names `radius` (0 or less: none).
constexpr float blast_radius(const HitRules& rules, float damage, float radius) {
  return radius > 0 || rules.radius_over < 0 ? radius : damage + rules.radius_over;
}

// The points a blast of `damage` and `radius` at `at` lands on `body`, before walls are asked:
// below 0 out of reach. A set that counts whole points may answer 0 within reach (a blow all the
// same); one that counts by the unit answers a fraction, and nothing at or under 0.
inline float blast_points(const HitRules& rules, Vec3f at, float damage, float radius,
                          const HitBody& body) {
  radius = blast_radius(rules, damage, radius);
  if (radius < 1) radius = 1;
  const float reach =
      rules.reach_to_middle ? hit_detail::to_middle(at, body) : hit_detail::to_box(at, body);
  if (reach > radius || (rules.rim_misses && reach == radius)) return -1;
  const float away = rules.points_to_middle == rules.reach_to_middle ? reach
                     : rules.points_to_middle ? hit_detail::to_middle(at, body)
                                              : hit_detail::to_box(at, body);
  if (rules.per_unit > 0) {
    const float points = damage - rules.per_unit * away;
    return points > 0 ? points : -1;
  }
  return static_cast<float>(static_cast<int32_t>(damage * (1.0f - away / radius)));
}

// The lines a blast must find one of clear to land on `body`, in the order they are tried.
inline std::array<Vec3f, 5> blast_sight(const HitRules& rules, const HitBody& body) {
  const Vec3f to = rules.sight_to_middle ? body.middle : body.place;
  const float s = rules.sight_spread;
  return {to, to + Vec3f{s, s, 0}, to + Vec3f{s, -s, 0}, to + Vec3f{-s, s, 0},
          to + Vec3f{-s, -s, 0}};
}

// The way a blast at `at` pushes `body` (not unit length), and the speed a blow of `points` adds
// along it (`own`: to the one who fired).
inline Vec3f blast_push_way(const HitRules& rules, Vec3f at, const HitBody& body) {
  return body.place - at + Vec3f{0, 0, rules.push_lift};
}
constexpr float blow_push(const HitRules& rules, float points, bool own) {
  if (rules.push_most > 0 && points > rules.push_most) points = rules.push_most;
  return points * (own ? rules.push_own : rules.push_a_point);
}

// The box a shot under `rules` is tested against for a living player at `place`, whose own box
// reaches `own_top` over it; `ducked`: he is down.
struct HitBox {
  Vec3f low, high;
};
constexpr HitBox shot_box(const HitRules& rules, Vec3f place, bool ducked, float own_top) {
  const float top = !ducked ? rules.box_over : rules.box_ducked > 0 ? rules.box_ducked : own_top;
  return {{place.x - rules.box_half, place.y - rules.box_half, place.z - rules.box_under},
          {place.x + rules.box_half, place.y + rules.box_half, place.z + top}};
}

// A line from `from` to `to` against `box` under `rules`: the share of the way it gets before it
// stops the set's skin short of the side it meets (1: it misses; 0: it starts inside or within
// the skin), and that side's normal.
struct ShotMeet {
  float fraction = 1;
  Vec3f normal;
  bool hit() const { return fraction < 1; }
};
inline ShotMeet shot_meets(const HitRules& rules, Vec3f from, Vec3f to, const HitBox& box) {
  const float within = rules.skin_reaches ? rules.skin : 0;
  float enter = -1, leave = 1;
  Vec3f normal;
  bool outside = false;
  for (int axis = 0; axis < 3; ++axis) {
    // How far outside each of the axis's two sides the line starts and ends.
    const float sides[2][2] = {{from[axis] - box.high[axis], to[axis] - box.high[axis]},
                               {box.low[axis] - from[axis], box.low[axis] - to[axis]}};
    for (int side = 0; side < 2; ++side) {
      const float before = sides[side][0], after = sides[side][1];
      if (before > 0) {
        outside = true;
        if (after >= before || after >= within) return {};  // never through this side
        const float f = (before - rules.skin) / (before - after);
        if (f > enter) {
          enter = f;
          normal = {};
          normal[axis] = side == 0 ? 1.0f : -1.0f;
        }
      } else if (after > 0) {
        const float f = (before + rules.skin) / (before - after);
        if (f < leave) leave = f;
      }
    }
  }
  if (!outside) return {0, {}};
  if (enter >= leave) return {};
  return {enter > 0 ? enter : 0, normal};
}

}  // namespace ge::shooter
