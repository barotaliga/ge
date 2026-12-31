// A worn player put into the classic bars' words (rtcw_over_status.hpp).
//
// ge:summary Worn weapons, rounds, armour, powers and pickups of a player as a classic status
// ge:keywords rtcw classic-remix cr_items worn-over rtcw_over_number armour-class
// ge:skill ui classic
// ge:test tests/rtcw_over_status_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_over_status.hpp"

#include <algorithm>
#include <array>

#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_items.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;

struct Place {
  std::string_view arm;
  hud::Weapon gun;  // Quake's slot
  int32_t number;   // Quake III Arena's own, and Quake II's nine beside them
};
constexpr auto kPlaces = std::to_array<Place>({
    {"gauntlet", hud::Weapon::melee, 1},
    {"blaster", hud::Weapon::melee, 1},
    {"machinegun", hud::Weapon::melee, 2},
    {"shotgun", hud::Weapon::shotgun, 3},
    {"super shotgun", hud::Weapon::double_shotgun, 3},
    {"nailgun", hud::Weapon::nailgun, 0},
    {"super nailgun", hud::Weapon::heavy_nailgun, 0},
    {"grenade launcher", hud::Weapon::grenade_launcher, 4},
    {"rocket launcher", hud::Weapon::rocket_launcher, 5},
    {"lightning gun", hud::Weapon::beam_gun, 6},
    {"chaingun", hud::Weapon::melee, 6},
    {"railgun", hud::Weapon::melee, 7},
    {"plasma gun", hud::Weapon::melee, 8},
    {"hyperblaster", hud::Weapon::melee, 8},
    {"bfg10k", hud::Weapon::melee, 9},
});

const Place* place_of(std::string_view arm) {
  const auto at = std::ranges::find(kPlaces, arm, &Place::arm);
  return at == kPlaces.end() ? nullptr : &*at;
}

}  // namespace

int32_t rtcw_over_number(std::string_view arm) {
  const Place* place = place_of(arm);
  return place != nullptr ? place->number : 0;
}

bool RtcwOverStatus::step(const RtcwOverSeen& seen, double t) {
  if (seen.worn == nullptr || seen.player == nullptr) return false;
  const gc::RtcwPlayerState& ps = *seen.player;
  if ((ps.entity_flags & gc::kRtcwFlagMountedGun) != 0) return false;
  const bool quake = gc::rtcw_worn_id(*seen.worn) == "q1";
  hud::Status& s = status;
  const int32_t health = ps.stats[gc::kRtcwStatHealth], armour = ps.stats[gc::kRtcwStatArmor];
  if (client_ != ps.client) {
    s = {};
    client_ = ps.client;
    health_ = health, armour_ = armour;
    taken_since_ = seen.taken_since;  // taken before he was watched
  }
  s.t = t;
  s.health = health;
  s.dead = health <= 0;
  s.armour = armour;
  s.multiplayer = false;  // a match here is won by its goals: no count of kills beside the charge
  s.armour_class =
      armour <= 0
          ? hud::ArmourClass::none
          : static_cast<hud::ArmourClass>(std::clamp(ps.stats[gc::kRtcwStatWornArmour], 1, 3));
  // What wears off by itself hurts nobody.
  if (hud::blow_took(health_, health) > 0 ||
      (health == health_ && hud::blow_took(armour_, armour) > 0))
    s.hurt_at = t;
  health_ = health, armour_ = armour;

  s.weapon = hud::Weapon::melee;
  s.owned = 0;
  s.ammo = {};
  s.lent = {.set = !quake};
  constexpr int32_t kBits = 32;
  for (int32_t w = 1; w < gc::kRtcwMaxWeapons; ++w) {
    const gc::RtcwWornArm* arm = gc::rtcw_worn_arm(seen.worn, w);
    const Place* place = arm != nullptr ? place_of(arm->name) : nullptr;
    if (place == nullptr) continue;
    const bool held = w == ps.weapon;
    if (!held && (static_cast<uint32_t>(ps.weapons[w / kBits]) >> (w % kBits) & 1) == 0) continue;
    const int32_t rounds = arm->cost > 0 ? gc::rtcw_worn_rounds(ps, w, seen.release) : -1;
    if (!quake) {
      const auto n = static_cast<size_t>(place->number);
      const bool fresh = (s.lent.carried >> n & 1) == 0;
      s.lent.carried |= 1U << n;
      if (held) s.lent.in_hand = place->number;
      if (held || (s.lent.in_hand != place->number && (fresh || rounds > s.lent.ammo[n])))
        s.lent.ammo[n] = rounds;
      continue;
    }
    if (held) s.weapon = place->gun;
    if (place->gun == hud::Weapon::melee) continue;
    s.owned = static_cast<uint8_t>(s.owned | 1U << (static_cast<unsigned>(place->gun) - 1));
    int& count = s.ammo[static_cast<size_t>(hud::ammo_of(place->gun))];
    count = std::max(count, rounds);
  }
  if (quake && s.weapon != hud::Weapon::melee)
    s.ammo[static_cast<size_t>(hud::ammo_of(s.weapon))] =
        std::max(0, gc::rtcw_worn_rounds(ps, ps.weapon, seen.release));

  if (seen.taken_since != taken_since_) {
    taken_since_ = seen.taken_since;
    const gc::RtcwWornItem* row = gc::rtcw_worn_item(seen.worn, seen.taken_item);
    if (row != nullptr) {
      s.picked_at_s = t;
      s.picked_model = row->model;
      if (row->gift == gc::RtcwWornGift::kWeapon) {
        const int32_t w = gc::rtcw_worn_item_weapon(seen.worn, seen.taken_item);
        const RtcwWornLook* look = rtcw_worn_look(seen.worn, w);
        const Place* place = look != nullptr ? place_of(look->arm) : nullptr;
        if (look != nullptr) s.picked_model = look->held;
        if (place != nullptr && place->gun != hud::Weapon::melee)
          s.picked_at[static_cast<size_t>(place->gun) - 1] = t;
      }
    }
  }
  const auto left = [&](int32_t power) {
    const int32_t until = ps.powerups[power];
    return until > seen.time_ms ? static_cast<double>(until - seen.time_ms) / 1000 : 0.0;
  };
  s.power_s = {};
  s.power_s[static_cast<size_t>(hud::Power::damage)] = left(gc::kRtcwPowerQuad);
  s.power_s[static_cast<size_t>(hud::Power::suit)] = left(gc::kRtcwPowerBattlesuit);
  return true;
}

}  // namespace shooters_edge::client
