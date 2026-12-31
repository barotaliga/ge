// HOW HARD A MONSTER IS, in two numbers every game's monsters are told by: the health it has and
// the damage it does a second while it attacks. Under classic remix a monster in another's place
// is made as hard as the one it replaces (`cr_monsters_match`, docs/goals/M159.md): it has that
// one's health at the map's skill, and every hit it deals is worth its own points times one
// factor, the replaced monster's damage a second over its own. Its attacks, speed, looks and
// sounds stay its own.
//
// Each game keeps its table in its own `defs/` (`q1_might`, `q2_might`), worked out from the rows
// and the steps its attacks run on, so the numbers follow them; a module's lent monsters are read
// here off their own rows (`lent_might`). `match_might` puts two side by side.
//
// - **Damage a second while attacking**: one attack from its first moment to its last, every shot
//   of it landing: its points (between the least and the most, the middle) over the seconds it
//   lasts. A shot that is thrown wide of him on purpose is not counted, a blast counts what it
//   does to whom it hits. A monster with blows and attacks from afar counts the mean of the two.
// - **What gives itself its health back after every hit** (`mends`, Quake's zombie) keeps its own
//   health: with more than its own no gun in the game would ever bring it down.
//
// ge:summary A monster's health and damage a second, and one made as hard as another
// ge:keywords monster-might cr_monsters_match match_might lent_might monster-balance remix
// ge:keywords match_health match_harm damage-per-second health
// ge:skill classic shooter
// ge:test tests/shooters_edge_monster_might_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>

#include "shooters_edge/classic/lent_monsters.hpp"

namespace ge::classic {

struct MonsterMight {
  std::string_view name;          // its class name, or its lender's word for it
  std::array<float, 4> health{};  // by skill, easiest first
  float harm = 0;                 // points a second while it attacks; 0 it never does
  bool mends = false;             // whole again after every hit: its health is never matched
};

// What a monster in another's place is given: its health (0: its own) and what each of its hits
// is worth, times its own points.
struct MonsterMatch {
  float health = 0;
  float harm = 1;
};

constexpr MonsterMatch match_might(const MonsterMight& own, const MonsterMight& replaced,
                                   size_t skill) {
  MonsterMatch m;
  if (!own.mends) m.health = replaced.health[std::min<size_t>(skill, 3)];
  if (own.harm > 0 && replaced.harm > 0) m.harm = replaced.harm / own.harm;
  return m;
}

// The keys of a map's entity that say it (client/remix/remix.hpp's `remix_monsters` writes them,
// the games' rules read them as the monster is spawned); an entity without them is its own.
inline constexpr std::string_view kMatchHealthKey = "match_health";
inline constexpr std::string_view kMatchHarmKey = "match_harm";

// The mean of attacks of two sorts: each sort's own mean first, so that three guns and one blow
// weigh as guns and a blow.
struct MightMean {
  float near = 0, far = 0;  // points a second, weighed
  float near_weight = 0, far_weight = 0;
  constexpr void add(bool blow, float a_second, float weight = 1) {
    (blow ? near : far) += a_second * weight;
    (blow ? near_weight : far_weight) += weight;
  }
  constexpr float mean() const {
    const float n = near_weight > 0 ? near / near_weight : 0;
    const float f = far_weight > 0 ? far / far_weight : 0;
    return near_weight > 0 && far_weight > 0 ? (n + f) / 2 : n + f;
  }
};

inline constexpr float kMightGravity = 800;  // units a second a second, a leap's fall

// A lent attack's points a second.
constexpr float lent_attack_harm(const LentAttack& a) {
  const float hit = a.damage_most > a.damage ? (a.damage + a.damage_most) / 2 : a.damage;
  const bool blasts = a.strike == LentStrike::burst ? a.splash > 0 : hit <= 0;
  const float points = blasts ? a.splash : hit;
  float seconds = a.windup_s + static_cast<float>(a.shots - 1) * a.every_s + a.recover_s;
  if (a.strike == LentStrike::leap) seconds += 2 * a.rise / kMightGravity;
  return points * static_cast<float>(a.count) * static_cast<float>(a.shots) /
         std::max(seconds, 0.1f);
}

// A lent monster's might, off its row. A gesture is no attack.
constexpr MonsterMight lent_might(const LentMonster& k) {
  MightMean all;
  for (const LentAttack& a : k.attacks)
    if (a.damage > 0 || a.damage_most > 0 || a.splash > 0)
      all.add(a.strike == LentStrike::blow, lent_attack_harm(a));
  return {k.name, k.health, all.mean(), false};
}

}  // namespace ge::classic
