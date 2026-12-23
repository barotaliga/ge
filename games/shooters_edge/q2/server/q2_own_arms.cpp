// Our own things in Quake II's rules (q2_own_arms.hpp).
//
// ge:summary Our own armour, health, ammunition and weapons taken by a player of Quake II's rules
// ge:keywords cr_items se own-arms sq_own_pick_up sq_own_body own-arsenal q2
// ge:skill shooter
// ge:test tests/shooters_edge_remix_q2_own_arms_test.cpp
#include "shooters_edge/q2/server/q2_own_arms.hpp"

#include <algorithm>
#include <string_view>

#include "shooters_edge/q2/server/q2_combat.hpp"
#include "shooters_edge/q2/server/q2_items.hpp"

namespace shooters_edge::server {

namespace {

// Which of ours each of the game's armour and health items is.
struct Place {
  std::string_view item, ours;
};
constexpr Place kArmours[] = {
    {"item_armor_shard", "armour_shard"},
    {"item_armor_jacket", "armour_light"},
    {"item_armor_combat", "armour_medium"},
    {"item_armor_body", "armour_heavy"},
};
constexpr Place kHealths[] = {
    {"item_health_small", "stim"},
    {"item_health", "health_small"},
    {"item_health_large", "health_medium"},
    {"item_health_mega", "health_mega"},
};
// The ammunitions ours fill: the game's kind, and ours.
struct Rounds {
  SqAmmo theirs;
  gc::OwnAmmoKind ours;
};
constexpr Rounds kRounds[] = {
    {SqAmmo::shells, gc::OwnAmmoKind::shells},   {SqAmmo::rockets, gc::OwnAmmoKind::rockets},
    {SqAmmo::bullets, gc::OwnAmmoKind::bullets}, {SqAmmo::cells, gc::OwnAmmoKind::cells},
    {SqAmmo::slugs, gc::OwnAmmoKind::slugs},     {SqAmmo::grenades, gc::OwnAmmoKind::bombs},
};

template <size_t N>
constexpr std::string_view ours_in(const Place (&places)[N], std::string_view item) {
  for (const Place& p : places)
    if (p.item == item) return p.ours;
  return {};
}

bool add_rounds(SqBody& b, SqAmmo kind, int rounds) {
  int& have = b.ammo[static_cast<int>(kind)];
  const int most = b.max_ammo[static_cast<int>(kind)];
  if (have >= most) return false;
  have = std::min(have + rounds, most);
  return true;
}

bool put_on(SqBody& b, const SqItem& it, const gc::OwnArmourRow& row) {
  if (b.armour_count >= gc::kOwnArmourMost) return false;
  b.armour_count = std::min(b.armour_count + row.points, gc::kOwnArmourMost);
  // The tier only picks the status bar's picture: the heaviest worn, a shard alone the lightest.
  const int tier =
      std::max({static_cast<int>(b.armour), static_cast<int>(SqArmour::jacket), it.amount});
  b.armour = static_cast<SqArmour>(tier);
  return true;
}

bool heal(SqBody& b, int item, const gc::OwnHealthRow& row) {
  const bool past = row.limit > gc::kOwnHealthFull;
  const int limit = past ? std::max(row.limit, b.max_health) : b.max_health;
  if (b.health >= limit) return false;
  b.health = std::min(b.health + row.points, limit);
  b.counts[item]++;
  return true;
}

}  // namespace

SqShotReport sq_shot_report(int w, int shots, bool ours) {
  const gc::OwnArm* a = ours ? sq_own_arm(w) : nullptr;
  const bool pistol = a != nullptr && w == int(SqWeapon::blaster);
  const int as = pistol ? int(SqWeapon::machinegun) : w;
  const bool rounds = a != nullptr && a->shot == gc::OwnShot::pellets;
  return {sq_flash_value(as, rounds ? a->count : shots), kSqWeapons[as].sound};
}

void sq_own_body(SqBody& b) {
  b.ours = true;
  for (const Rounds& r : kRounds)
    b.max_ammo[static_cast<int>(r.theirs)] = gc::own_ammo(r.ours)->most;
}

std::optional<bool> sq_own_pick_up(int item, SqBody& b, int count) {
  const SqItem& it = kSqItems[item];
  const std::string_view name = it.classname;
  switch (it.kind) {
    case SqKind::armour:
      if (const auto* row = gc::own_armour(ours_in(kArmours, name))) return put_on(b, it, *row);
      return std::nullopt;
    case SqKind::health:
      if (const auto* row = gc::own_health(ours_in(kHealths, name))) return heal(b, item, *row);
      return std::nullopt;
    case SqKind::weapon: {
      const gc::OwnArm* a = nullptr;
      for (int w = 0; w < kSqWeaponCount && a == nullptr; w++)
        if (kSqWeapons[w].arsenal == SqArsenal::own && kSqWeapons[w].item != nullptr &&
            name == kSqWeapons[w].item)
          a = sq_own_arm(w);
      if (a == nullptr) return std::nullopt;
      add_rounds(b, it.ammo, a->found_with);  // a weapon is always taken
      b.counts[item]++;
      return true;
    }
    case SqKind::ammo:
      for (const Rounds& r : kRounds)
        if (r.theirs == it.ammo)
          return add_rounds(b, it.ammo, count > 0 ? count : gc::own_ammo(r.ours)->box);
      return std::nullopt;
    default:
      return std::nullopt;
  }
}

}  // namespace shooters_edge::server
