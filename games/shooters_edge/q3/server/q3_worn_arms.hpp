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
// Nine of Quake II's: the blaster in the gauntlet's slot (it fires on the press, and takes no
// rounds), the machinegun, the super shotgun in the shotgun's, the chaingun in the lightning
// gun's (one bullet a shot, then two, then three as it is held), the hyperblaster in the plasma
// gun's, the railgun, its grenade launcher and rocket launcher, and the BFG (its ball leaves 0.8 s
// after the press, strikes with lasers in flight and bursts on all it and its owner see). Each is
// ready again after its own fire run (q2/defs/q2_arms.hpp), and a hit pushes by the weapon's own
// knockback. Quake II's shotgun and hand grenade have no slot.
//
// What stays Quake III Arena's: the items and the rounds they give, the weapons' looks and
// sounds on the wire (a nail flies as a plasma ball), the muzzle a shot starts from and the
// damage power. A grenade comes off a wall by its own game's rule (`bounce`).
//
// ge:summary Another game's weapons by Quake III Arena's weapon number: rows, hit set, clocks
// ge:keywords q3 remix cr_items sv_wear worn-arms wear quake-weapons weapon-rows hit-set
// ge:keywords worn-clock axe nailgun super-shotgun quake2-weapons blaster chaingun hyperblaster
// ge:skill shooter classic
// ge:test tests/shooters_edge_remix_q3_q1_arms_test.cpp
// ge:test tests/shooters_edge_remix_q3_q2_arms_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "shooter/hit_rules.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/q2/defs/q2_arms.hpp"
#include "shooters_edge/q3/defs/q3_arms.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"

namespace shooters_edge::server {

struct Q3Wear {
  std::string_view id;  // the game whose weapons these are
  const ge::shooter::HitRules* hits = nullptr;
  const profiles::WeaponRow* arm[ge::classic::kQ3WeaponCount] = {};
  ge::classic::Q3WornClock clock{};
  ge::classic::Q3OtherBounce bounce{};  // how its grenade comes off a wall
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
// Quake's grenade rests on a floor once it rises slower than 60; Quake II's once it moves slower.
constexpr Q3Wear q3_wear_bouncing(Q3Wear w, ge::classic::Q3OtherBounce bounce) {
  w.bounce = bounce;
  return w;
}
inline constexpr Q3Wear kQ3WearsQuake = q3_wear_bouncing(
    q3_wear_of("q1", ge::shooter::kQ1Hits, profiles::kQ1Weapons, kQ3SlotsAsQuake, true),
    {.rest_up = true});

// Quake II's eight, numbered here by the slot each takes: its rounds a shot and its time between
// shots from its own row.
constexpr profiles::WeaponRow q3_worn_q2(int32_t slot, ge::classic::Q2ArmId id) {
  return profiles::q2_worn(slot, id, profiles::Ammo::none, "-", "-", "-", "-", "-", "-", 0);
}
// The BFG takes one of the arena's boxes of its ammunition a shot (15), as Quake II's takes one
// pack of cells (50): its shots in a box as Quake II's in a pack.
inline constexpr int32_t kQ3WornBfgCost = 15;
constexpr profiles::WeaponRow q3_worn_q2_bfg() {
  profiles::WeaponRow row = q3_worn_q2(9, ge::classic::Q2ArmId::bfg);
  row.cost = kQ3WornBfgCost;
  return row;
}
inline constexpr profiles::WeaponRow kQ3WornQ2Rows[] = {
    q3_worn_q2(1, ge::classic::Q2ArmId::blaster),
    q3_worn_q2(2, ge::classic::Q2ArmId::machinegun),
    q3_worn_q2(3, ge::classic::Q2ArmId::super_shotgun),
    q3_worn_q2(4, ge::classic::Q2ArmId::grenade_launcher),
    q3_worn_q2(5, ge::classic::Q2ArmId::rocket_launcher),
    q3_worn_q2(6, ge::classic::Q2ArmId::chaingun),
    q3_worn_q2(7, ge::classic::Q2ArmId::railgun),
    q3_worn_q2(8, ge::classic::Q2ArmId::hyperblaster),
    q3_worn_q2_bfg(),
};
inline constexpr int8_t kQ3SlotsAsQuake2[ge::classic::kQ3WeaponCount] = {0, 1, 2, 3, 4, 5,
                                                                         6, 7, 8, 9, 0};
inline constexpr Q3Wear kQ3WearsQuake2 = q3_wear_bouncing(
    q3_wear_of("q2", ge::shooter::kQ2Hits, kQ3WornQ2Rows, kQ3SlotsAsQuake2, true), {});

// The Quake II weapon a worn row fires, when it is one.
constexpr ge::classic::Q2ArmId q3_worn_q2_id(const profiles::WeaponRow& row) {
  return static_cast<ge::classic::Q2ArmId>(static_cast<int>(row.fire) -
                                           static_cast<int>(profiles::kFireQ2First));
}

// The wear `sv_wear` names, or null (the game's own weapons).
constexpr const Q3Wear* q3_wear(std::string_view id) {
  for (const Q3Wear* wear : {&kQ3WearsQuake, &kQ3WearsQuake2})
    if (id == wear->id) return wear;
  return nullptr;
}

}  // namespace shooters_edge::server
