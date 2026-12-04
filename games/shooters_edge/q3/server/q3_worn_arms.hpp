// ANOTHER GAME'S WEAPONS IN QUAKE III ARENA'S SLOTS (classic remix's `cr_items`, the server's
// `sv_wear`). A wear names, by Quake III Arena's weapon number, the row of the weapon the slot
// fires instead (`profiles::WeaponRow`: its kind of shot, its damage, its clock, its rounds a
// shot), the hit set those weapons bring (genres/shooter/hit_rules.hpp) and the clocks the
// player's move runs them by. A slot with no row keeps Quake III Arena's own weapon.
//
// Quake's eight: the axe in the gauntlet's slot (it swings on the press), the shotgun in the
// machinegun's, the super shotgun in the shotgun's, the nailgun in the plasma gun's, the super
// nailgun in the railgun's, and its grenade launcher, rocket launcher and lightning gun in their
// namesakes'. The BFG keeps its own.
//
// What stays Quake III Arena's: the items and the rounds they give, the weapons' looks and
// sounds on the wire (a nail flies as a plasma ball), the muzzle a shot starts from and the
// damage power.
//
// ge:summary Another game's weapons by Quake III Arena's weapon number: rows, hit set, clocks
// ge:keywords q3 remix cr_items sv_wear worn-arms wear quake-weapons weapon-rows hit-set
// ge:keywords worn-clock axe nailgun super-shotgun
// ge:skill shooter classic
// ge:test tests/shooters_edge_remix_q3_q1_arms_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "shooter/hit_rules.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/q3/defs/q3_arms.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"

namespace shooters_edge::server {

struct Q3Wear {
  std::string_view id;  // the game whose weapons these are
  const ge::shooter::HitRules* hits = nullptr;
  const profiles::WeaponRow* arm[ge::classic::kQ3WeaponCount] = {};
  ge::classic::Q3WornClock clock{};
};

// Seconds as the nearest whole millisecond.
constexpr int32_t whole_ms(float seconds) {
  const float ms = seconds * 1000.0f;
  const auto under = static_cast<int32_t>(ms);
  return ms - static_cast<float>(under) < 0.5f ? under : under + 1;
}

// `rows` by their slot (1 up) into the weapon numbers `slot_of` gives them (0: none).
constexpr Q3Wear q3_wear_of(std::string_view id, const ge::shooter::HitRules& hits,
                            std::span<const profiles::WeaponRow> rows,
                            const int8_t (&slot_of)[ge::classic::kQ3WeaponCount], bool swings) {
  Q3Wear w{id, &hits};
  w.clock.swings = swings;
  for (int n = 0; n < ge::classic::kQ3WeaponCount; ++n)
    for (const profiles::WeaponRow& r : rows) {
      if (slot_of[n] == 0 || r.slot != slot_of[n]) continue;
      w.arm[n] = &r;
      w.clock.refire_ms[n] = whole_ms(r.refire);
      w.clock.cost[n] = r.cost;
    }
  return w;
}

// Quake's slots by Quake III Arena's weapon number (none, gauntlet, machinegun, shotgun, grenade
// launcher, rocket launcher, lightning gun, railgun, plasma gun, BFG, hook).
inline constexpr int8_t kQ3SlotsAsQuake[ge::classic::kQ3WeaponCount] = {0, 1, 2, 3, 6, 7,
                                                                        8, 5, 4, 0, 0};
inline constexpr Q3Wear kQ3WearsQuake =
    q3_wear_of("q1", ge::shooter::kQ1Hits, profiles::kQ1Weapons, kQ3SlotsAsQuake, true);

// The wear `sv_wear` names, or null (the game's own weapons).
constexpr const Q3Wear* q3_wear(std::string_view id) {
  return id == kQ3WearsQuake.id ? &kQ3WearsQuake : nullptr;
}

}  // namespace shooters_edge::server
