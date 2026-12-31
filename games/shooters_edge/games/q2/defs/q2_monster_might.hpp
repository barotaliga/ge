// QUAKE II'S MONSTERS' MIGHT (classic/monster_might.hpp): each one's health and damage a second,
// worked out from its roster row by the timeline its attacks run on (q2_monster_attacks.hpp's
// `begin` and `step`).
//
// ge:summary Quake II's monsters' health and damage a second, for a remixed monster made as hard
// ge:keywords q2 monster-might q2_might cr_monsters_match monster-balance remix attack-timing
// ge:skill classic shooter
// ge:test tests/shooters_edge_monster_might_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_built.hpp"

#include <algorithm>
#include <string_view>

#include "shooters_edge/classic/monster_might.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_attacks.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_kinds.hpp"

namespace ge::classic {

namespace q2_acts {

// An attack swung or swept across him is on him for a quarter of its shots.
inline constexpr float kSweptShare = 0.25f;

// The loops an attack makes past its first, on average, at skill 1.
constexpr float loops_more(const Attack& a) {
  if (a.again <= 0 || a.again_skill > 1) return 0;
  float all = 0, chance = 1;
  for (int n = 0; n < (a.again_max > 0 ? a.again_max : 50); n++) all += chance *= a.again;
  return all;
}

// The points of one shot of `a` that lands.
constexpr float shot_points(const Attack& a) {
  const auto least = static_cast<float>(a.damage);
  const float hit = std::max(least, (least + static_cast<float>(a.damage_max)) / 2);
  switch (a.fire) {
    case Fire::bolt:
    case Fire::pellets:
    case Fire::guns:
    case Fire::laser:
      return hit * static_cast<float>(a.count);
    case Fire::rockets:  // a rack goes at once
      return a.every > 0 ? hit * static_cast<float>(a.count) : hit;
    case Fire::sweep:
      return hit * kSweptShare;
    case Fire::burst:
      return a.swung ? hit * kSweptShare : hit;
    default:
      return hit;
  }
}

// The points a second of `a`.
constexpr float attack_harm(const Attack& a) {
  const float hit = shot_points(a);
  float points = hit, seconds = a.windup + a.recover;
  if (a.every > 0) {
    const auto shots_in = [&](int in_loop, int every) {
      const int n = (in_loop + every - 1) / every;
      return static_cast<float>(a.shots > 0 ? std::min(n, a.shots) : n);
    };
    const int loop = frames(a.loop), every = frames(a.every);
    const int later = a.again_loop > 0 ? frames(a.again_loop) : loop;
    const int later_every = a.again_every > 0 ? frames(a.again_every) : every;
    const float more = loops_more(a);
    points = hit * (shots_in(loop, every) + more * shots_in(later, later_every));
    seconds += (static_cast<float>(loop) + more * static_cast<float>(later)) * 0.1f;
  } else if (a.fire == Fire::burst || a.fire == Fire::laser) {  // one a frame, both ends counted
    const float hold = a.burst_max > 0 ? (a.burst_min + a.burst_max) / 2 : 0.1f;
    points = hit * (hold * 10 + 1);
    seconds += hold;
  } else if (a.fire == Fire::rockets) {
    points = hit * static_cast<float>(a.count);
    seconds += 0.2f * static_cast<float>(a.count - 1) + 0.1f;
  } else if (a.fire == Fire::drain) {  // the first touch, then a frame at a time for a second
    points = static_cast<float>(a.damage + 10 * a.damage_max);
    seconds += 1;
  } else if (a.fire == Fire::leap) {
    seconds += 2 * a.rise / kMightGravity;
  }
  return points / std::max(seconds, 0.1f);
}

}  // namespace q2_acts

constexpr MonsterMight q2_might_of(const roster::Kind& k) {
  MightMean all;
  for (const roster::Attack& a : k.melee)
    if (a.fire != roster::Fire::none) all.add(true, q2_acts::attack_harm(a));
  for (const roster::Attack& a : k.missile)
    if (a.fire != roster::Fire::none) all.add(false, q2_acts::attack_harm(a), a.weight);
  const auto health = static_cast<float>(k.health);
  return {k.classname, {health, health, health, health}, all.mean(), false};
}

// `classname`'s in the base game or, with none there, in a pack; no health: not one of Quake II's.
constexpr MonsterMight q2_might(std::string_view classname) {
  for (const Q2Pack pack : {Q2Pack::base, Q2Pack::reckoning, Q2Pack::ground_zero})
    if (const int k = roster::kind_named_scan(classname, pack); k >= 0)
      return q2_might_of(roster::kKinds[size_t(k)]);
  return {};
}

}  // namespace ge::classic
