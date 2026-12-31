// QUAKE'S MONSTERS' MIGHT (classic/monster_might.hpp): each one's health off its roster row, and
// its damage a second worked out by running its attacks' own steps (q1_monster_attacks.hpp) over a
// host that only counts, so a change to an attack changes the number too.
//
// ge:summary Quake's monsters' health and damage a second, for a remixed monster made as hard
// ge:keywords q1 monster-might q1_might cr_monsters_match monster-balance remix
// ge:skill classic shooter
// ge:test tests/shooters_edge_monster_might_test.cpp
#pragma once

#include "shooters_edge/games/q1/defs/q1_built.hpp"

#include <array>
#include <cstddef>
#include <iterator>
#include <string_view>

#include "shooters_edge/classic/monster_might.hpp"
#include "shooters_edge/games/q1/defs/q1_monster_attacks.hpp"
#include "shooters_edge/games/q1/defs/q1_monster_kinds.hpp"

namespace ge::classic {

namespace q1_acts {

// A world where everything reaches him: the points alone are kept.
struct Tally {
  float points = 0;
  float claw_now = 0;
  float drawn = 0.5f;
  constexpr float roll() { return drawn; }
  constexpr float foe_dist() { return 0; }
  constexpr bool sees_foe() { return true; }
  constexpr void aim() {}
  constexpr void charge(float) {}
  constexpr void say(Voice, std::string_view) {}
  constexpr void flash(bool) {}
  constexpr void pellets(int count, float each, float) {
    points += static_cast<float>(count) * each;
  }
  constexpr void blow(int draws, float most) { points += static_cast<float>(draws) * most / 2; }
  constexpr void claws(float hit) { points += hit; }
  constexpr void hurl(const Thrown& t, int, float aside) {
    if (aside > kFanStep || aside < -kFanStep) return;  // a fan's outer bolts pass him by
    if (aside != 0) points += t.hit / 2;                // the two beside him: one of them meets him
    if (aside == 0) points += t.hit > 0 ? t.hit : t.splash;
  }
  constexpr void stroke(float, float hit) { points += hit; }
  constexpr float claw() { return claw_now; }
  constexpr void set_claw(float most) { claw_now = most; }
};

inline constexpr float kStepS = 0.1f;

// The points a second of `kind`'s attack in `slot`, its rolls all `drawn`.
constexpr float slot_harm(std::string_view kind, Slot slot, float drawn = 0.5f) {
  Tally t;
  t.drawn = drawn;
  int n = 1;
  while (step(t, kind, slot, n)) n++;
  return t.points / (static_cast<float>(n) * kStepS);
}

}  // namespace q1_acts

constexpr MonsterMight q1_might_of(const Q1MonsterKind& k) {
  using q1_acts::Slot;
  MightMean all;
  if (k.classname == "monster_shambler")  // the smash one time in three, else a swipe
    all.add(true, 0.33f * q1_acts::slot_harm(k.classname, Slot::melee, 0) +
                      0.67f * q1_acts::slot_harm(k.classname, Slot::melee));
  else if (k.melee.set())
    all.add(true, q1_acts::slot_harm(k.classname, Slot::melee));
  if (k.missile.set()) all.add(false, q1_acts::slot_harm(k.classname, Slot::missile));
  if (k.leap.set()) {
    const q1_acts::Leap l = q1_acts::leap_of(k.classname);
    const float seconds = (k.leap.last - k.leap.first + 1) * q1_acts::kStepS;
    if (l.leaps())
      all.add(false, (l.hit + l.hit_more / 2) / seconds);
    else  // the death knight's run at him, a blow as it goes
      all.add(true, q1_acts::slot_harm(k.classname, Slot::charge));
  }
  return {k.classname,
          {k.health, k.health, k.health, k.health},
          all.mean(),
          k.classname == "monster_zombie"};
}

inline constexpr auto kQ1MonsterMights = [] {
  std::array<MonsterMight, std::size(kQ1Monsters)> out{};
  for (size_t i = 0; i < out.size(); i++) out[i] = q1_might_of(kQ1Monsters[i]);
  return out;
}();

// `classname`'s, null: not one of Quake's.
constexpr const MonsterMight* q1_might(std::string_view classname) {
  if (classname == "monster_ogre_marksman") classname = "monster_ogre";
  for (const MonsterMight& m : kQ1MonsterMights)
    if (m.name == classname) return &m;
  return nullptr;
}

}  // namespace ge::classic
