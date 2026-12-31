// Another game's status bar over Quake III Arena's rules (q3_over_status.hpp).
//
// ge:summary Fills the classic bars' status from a Quake III Arena player wearing their things
// ge:keywords q3 remix worn-over q3_over_step armour-class rounds-a-kind
// ge:skill ui shooter classic
// ge:test tests/shooters_edge_q3_worn_bar_test.cpp
#include "shooters_edge/games/q3/client/q3_over_status.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_worn_items.hpp"
#include "shooters_edge/games/q3/hud/q3_hud.hpp"
#include "shooters_edge/games/q3/hud/q3_hud_feed.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;

namespace {

constexpr int kWeapons = std::min<int>(gc::kQ3WeaponCount, hud::kQ3HudSlots);

const gc::Q3Item* item_of(int number) {
  const auto items = gc::q3_items(true);
  return number > 0 && size_t(number) < items.size() ? &items[size_t(number)] : nullptr;
}

// The gun of Quake's the weapon `n` is under `wear`; melee for none.
hud::Weapon gun_of(const server::Q3Wear& wear, int n) {
  if (n <= 0 || n >= kWeapons || wear.arm[n] == nullptr) return hud::Weapon::melee;
  return static_cast<hud::Weapon>(std::clamp(wear.arm[n]->slot - 1, 0, hud::kGuns));
}

// The armour tier `item` gives under `wear`; 0 for none, or for a shard.
int tier_of(const server::Q3Wear& wear, const gc::Q3Item* item) {
  if (item == nullptr) return 0;
  const gc::Q3WornItem* row = gc::q3_worn_item(wear.items, item->class_name);
  return row != nullptr ? std::max(row->tier, 0) : 0;
}

// The least tier whose piece holds `points`.
int tier_holding(std::string_view id, int points) {
  const bool quake = id == "q1";
  if (points <= (quake ? 100 : 50)) return 1;
  return points <= (quake ? 150 : 100) ? 2 : 3;
}

}  // namespace

bool q3_bar_over(const server::Q3Wear* wear) {
  return wear != nullptr && wear->items != nullptr &&
         (wear->id == "q1" || wear->id == "q2" || wear->id == "rtcw");
}

void q3_over_step(Q3OverMemory& kept, const server::Q3Wear& wear, const gc::Q3PlayerState& me,
                  const hud::Q3HudMemory& memory, int time, double t) {
  if (kept.client != me.client) {
    kept = {};
    kept.client = me.client;
    kept.health = me.stats[gc::kQ3StatHealth];
    kept.pickup_since = memory.pickup_since;  // taken before he was watched
  }
  hud::Status& s = kept.status;
  s.t = t;
  s.health = me.stats[gc::kQ3StatHealth];
  s.dead = s.health <= 0;
  s.armour = me.stats[gc::kQ3StatArmor];
  s.frags = me.persistant[gc::kQ3PersScore];
  s.multiplayer = true;

  // The rounds and the weapons.
  const int bits = me.stats[gc::kQ3StatWeapons];
  s.weapon = gun_of(wear, me.weapon);
  s.owned = 0;
  s.ammo = {};
  s.lent = {};
  s.lent.set = true;
  s.lent.in_hand = me.weapon > 0 && me.weapon < kWeapons ? me.weapon : 0;
  for (int n = 1; n < kWeapons; ++n) {
    s.lent.ammo[size_t(n)] = me.ammo[n];
    if (wear.arm[n] != nullptr) s.lent.held[size_t(n)] = wear.arm[n]->view;
    if ((bits >> n & 1) == 0) continue;
    s.lent.carried |= 1u << n;
    const hud::Weapon gun = gun_of(wear, n);
    if (gun == hud::Weapon::melee) continue;
    s.owned = static_cast<uint8_t>(s.owned | (1u << (static_cast<int>(gun) - 1)));
    int& count = s.ammo[size_t(hud::ammo_of(gun))];
    count = std::max(count, me.ammo[n]);
  }
  if (s.weapon != hud::Weapon::melee && s.lent.in_hand > 0)
    s.ammo[size_t(hud::ammo_of(s.weapon))] = std::max(0, me.ammo[me.weapon]);

  // What he took since the last frame.
  const bool took = memory.pickup_since != kept.pickup_since;
  const gc::Q3Item* item = took ? item_of(memory.pickup_item) : nullptr;
  kept.pickup_since = memory.pickup_since;
  if (item != nullptr) {
    s.picked_at_s = t;
    const gc::Q3WornItem* row = gc::q3_worn_item(wear.items, item->class_name);
    const bool weapon = item->kind == gc::kQ3ItemWeapon && item->tag > 0 && item->tag < kWeapons;
    if (weapon && wear.arm[item->tag] != nullptr) {
      s.picked_model = std::string(wear.arm[item->tag]->view);
      if (const hud::Weapon gun = gun_of(wear, item->tag); gun != hud::Weapon::melee)
        s.picked_at[size_t(gun) - 1] = t;
    } else {
      s.picked_model = row != nullptr ? std::string(row->model) : std::string();
    }
  }

  int tier = static_cast<int>(s.armour_class);
  if (const int taken = tier_of(wear, item); taken > 0) tier = taken;
  if (s.armour <= 0) {
    tier = 0;
  } else if (tier == 0) {
    tier = tier_holding(wear.id, s.armour);
  }
  s.armour_class = static_cast<hud::ArmourClass>(tier);

  // A blow: health or armour gone down with no spawn between.
  if (hud::blow_took(kept.health, s.health) > 0 ||
      (s.health <= kept.health && hud::blow_took(kept.armour, s.armour) > 0))
    s.hurt_at = t;
  kept.health = s.health;
  kept.armour = s.armour;

  const auto left = [&](int power) {
    const int until = me.powerups[power];
    return until > time ? double(until - time) / 1000 : 0.0;
  };
  s.power_s = {};
  s.power_s[size_t(hud::Power::damage)] = left(gc::kQ3PowerQuad);
  s.power_s[size_t(hud::Power::suit)] = left(gc::kQ3PowerBattleSuit);
  if (wear.id == "q1") s.power_s[size_t(hud::Power::cloak)] = left(gc::kQ3PowerInvisibility);
}

void q3_over_clear(const server::Q3Wear& wear, hud::Q3HudInput& in) {
  in.on.status = false;
  in.on.ammo_warning = false;
  in.select_since = 0;
  in.pickup_since = 0;
  if (wear.id == "rtcw") return;  // whose bar shows no powers: this game's own timers stay
  in.power_until[gc::kQ3PowerQuad] = 0;
  in.power_until[gc::kQ3PowerBattleSuit] = 0;
  if (wear.id == "q1") in.power_until[gc::kQ3PowerInvisibility] = 0;
}

}  // namespace shooters_edge::client
