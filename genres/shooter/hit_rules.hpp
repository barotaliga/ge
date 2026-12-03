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
// Every function is pure and whole in floats, so a set gives the same answer in every game.
//
// ge:summary A game's rules for a blast on a body as one set: reach, points, sight lines, push
// ge:keywords hit-rules hit-set blast radius-damage falloff sight-lines push knockback cr_items
// ge:keywords remix q1 q2 q3 hit_set hit_by_number blast_points blast_sight blast_push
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
};

inline constexpr HitRules kQ1Hits{.id = "q1",
                                  .reach_to_middle = true,
                                  .points_to_middle = true,
                                  .per_unit = 0.5f,
                                  .push_a_point = 8,
                                  .push_own = 8,
                                  .radius_over = 40};
inline constexpr HitRules kQ2Hits{
    .id = "q2", .points_to_middle = true, .per_unit = 0.5f, .push_a_point = 2.5f, .push_own = 8};
inline constexpr HitRules kQ3Hits{.id = "q3",
                                  .rim_misses = true,
                                  .sight_to_middle = true,
                                  .push_lift = 24,
                                  .push_a_point = 5,
                                  .push_own = 5,
                                  .push_most = 200};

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

}  // namespace ge::shooter
