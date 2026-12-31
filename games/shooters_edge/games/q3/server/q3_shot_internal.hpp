// A SHOT BEING FIRED by Quake III Arena's rules, as the files that fire one share it: who fires,
// along what axes from where, at what strength, tested by whose hit set; a missile of another
// game's weapon sent on its way.
//
// ge:summary Quake III Arena's shot in hand: aim, muzzle, damage power, hit set, a worn missile's
// ge:summary launch
// ge:keywords q3-shot take_aim launch_worn flight reward_rail count_hit worn-shots
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"
#include "shooters_edge/profiles/arsenal.hpp"

namespace shooters_edge::server::detail::q3_shot {

inline constexpr int32_t kNoMark = 255;  // a rail's end that leaves no explosion

inline bool takes_mark(const gc::Q3Trace& hit) {
  return !(hit.surface_flags & gc::kQ3SurfNoImpact);
}
inline bool is_flesh(const Q3Ent& e) { return e.take_damage && e.is_client; }

struct Shot {
  Q3Game& g;
  Q3Ent& by;
  Q3Client& c;
  sh::ViewAxes aim;
  sh::Vec3f muzzle;
  bool quad = false;
  float harm = 1;  // the damage power's, doubled by Team Arena's doubler
  // Whose rules its lines are tested by: the game's own unless the weapon is another game's.
  const sh::HitRules* hits = &sh::kQ3Hits;

  int32_t me() const { return by.s.number; }
  // A damage under the damage power, cut to a whole number.
  int32_t hurts(int32_t base) const {
    return harm != 1 ? static_cast<int32_t>(static_cast<float>(base) * harm) : base;
  }
  gc::Q3Trace line(sh::Vec3f end) const { return q3_shot_trace(g, *hits, muzzle, end, me()); }
  gc::Q3Trace reach(float far) const { return line(sh::mad(muzzle, far, aim.forward)); }
  void hurt(Q3Ent& target, const sh::Vec3f& at, int32_t damage, int32_t means, int32_t knock = -1) {
    q3_damage(g, target,
              {.damage = damage,
               .means = means,
               .inflictor = me(),
               .attacker = me(),
               .dir = &aim.forward,
               .point = &at,
               .hits = hits,
               .knock = knock});
  }
  // A hit on a living player of another side, counted.
  void count_hit(const Q3Ent& target) { c.accuracy_hits += q3_counts_as_hit(g, target, me()); }
};

Shot take_aim(Q3Game& g, Q3Ent& e);
// Two rail hits in a row (a shot through two bodies is two) are rewarded; a miss starts over.
void reward_rail(Shot& shot, int hits);
// A flight from `from` at `rate` a second, starting now.
gc::Q3Trajectory flight(const Shot& shot, sh::Vec3f from, sh::Vec3f rate, bool falls);
// A missile launched on `path` with the row's numbers: it looks and is told as `look`'s own
// (the slot's, or the plasma ball for a slot that throws nothing), and flies, lands and bursts by
// the worn set.
Q3Ent& launch_worn(Shot& shot, int32_t look, const gc::Q3Trajectory& path, gc::Q3Missile row);

// A beam fired with the firer's head under water lets every cell go at once round him: the row's
// discharge a cell, reaching and falling off by the worn set, the firer in it too.
void worn_discharge(Shot& shot, const profiles::WeaponRow& row, int32_t weapon);

// QUAKE'S WEAPONS (q3_worn_q1_shots.cpp): `row`'s shot, `whole` false when its last round alone
// fires; and the axe's cut, a fifth of a second after its swing.
void fire_worn_q1(Shot& shot, const profiles::WeaponRow& row, int32_t weapon, bool whole);
void cut_worn_q1(Shot& shot);

// QUAKE II'S WEAPONS (q3_worn_q2_shots.cpp): `row`'s shot, `whole` false when its last round alone
// fires; and what the player's clock still owes of one (the chaingun's burst, the BFG's ball).
void fire_worn_q2(Shot& shot, const profiles::WeaponRow& row, int32_t weapon, bool whole);
void fire_owed_q2(Q3Game& g, Q3Ent& e);

}  // namespace shooters_edge::server::detail::q3_shot
