// Return to Castle Wolfenstein's single player pickups (rtcw_sp_pickup.hpp).
//
// ge:summary Return to Castle Wolfenstein's pickups: the wants, and the gifts by kind of item
// ge:keywords rtcw pickup item weapon ammo health armor stamina holdable key
// ge:skill shooter classic
// ge:test tests/rtcw_game_items_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_sp_pickup.hpp"

#include <algorithm>
#include <array>

#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"

namespace ge::classic {

namespace {

constexpr int32_t kFullStaminaMs = 60000;

bool holds(const RtcwPlayerState& ps, int32_t weapon) {
  return ((uint32_t(ps.weapons[weapon / 32]) >> (weapon % 32)) & 1U) != 0;
}

void hold(RtcwPlayerState& ps, int32_t weapon) {
  int32_t& word = ps.weapons[weapon / 32];
  word = int32_t(uint32_t(word) | 1U << (weapon % 32));
}

bool a_charge(int32_t weapon) {
  return weapon == kRtcwWeaponGrenadeLauncher || weapon == kRtcwWeaponGrenadePineapple ||
         weapon == kRtcwWeaponDynamite;
}

// Its rounds are all in the weapon: none are carried beside it.
bool all_in_clip(int32_t weapon) {
  return a_charge(weapon) || weapon == kRtcwWeaponTesla || weapon == kRtcwWeaponFlamethrower;
}

bool room_for(const RtcwPlayerState& ps, int32_t rounds) {
  const RtcwSpWeapon& w = rtcw_sp_weapon(rounds);
  return all_in_clip(rounds) ? ps.ammo_clip[rounds] < w.clip_most : ps.ammo[rounds] < w.ammo_most;
}

void take_weapon(const RtcwOffer& o, RtcwPlayerState& ps, core::Rng& dice) {
  struct Along {
    int32_t taken, comes;
  };
  static constexpr std::array<Along, 5> kAlong = {{
      {kRtcwWeaponSnooperscope, kRtcwWeaponGarand},
      {kRtcwWeaponGarand, kRtcwWeaponSnooperscope},
      {kRtcwWeaponFg42scope, kRtcwWeaponFg42},
      {kRtcwWeaponFg42, kRtcwWeaponFg42scope},
      {kRtcwWeaponSniperrifle, kRtcwWeaponMauser},
  }};
  int32_t weapon = o.item->tag;
  int32_t rounds = std::max(o.count, 0);
  if (o.count == 0) rounds = rtcw_sp_found_rounds(weapon, core::next(dice));
  if (weapon == kRtcwWeaponColt && holds(ps, weapon)) weapon = kRtcwWeaponAkimbo;
  const bool had = holds(ps, weapon);
  hold(ps, weapon);
  for (const Along& a : kAlong)
    if (a.taken == weapon) hold(ps, a.comes);
  rtcw_sp_add_rounds(ps, weapon, rounds, !had);
}

int32_t by_skill(const RtcwOffer& o) { return o.item->by_skill[std::clamp(o.skill, 0, 3)]; }

void heal(RtcwPlayerState& ps, int32_t by, int32_t most) {
  int32_t& health = ps.stats[kRtcwStatHealth];
  health = std::min(health + by, most);
}

void take_health(const RtcwOffer& o, RtcwPlayerState& ps) {
  constexpr int32_t kSmall = 5, kMega = 100;  // the two that go past the most
  const int32_t given = o.item->quantity;
  const int32_t most = ps.stats[kRtcwStatMaxHealth] * (given == kSmall || given == kMega ? 2 : 1);
  heal(ps, o.count != 0 ? o.count : o.helpings == 1 ? given : by_skill(o), most);
}

void take_power(const RtcwOffer& o, RtcwPlayerState& ps) {
  constexpr int32_t kSecondMs = 1000, kBrandyHeals = 10;
  int32_t& until = ps.powerups[o.item->tag];
  const bool stamina = o.item->tag == kRtcwPowerNofatigue;  // counted down, not until a time
  if (until == 0 && !stamina) until = o.now - o.now % kSecondMs;
  until += (o.count != 0 ? o.count : o.item->quantity) * kSecondMs;
  if (!stamina) return;
  if (o.item->class_name == "item_stamina_brandy")
    heal(ps, kBrandyHeals, ps.stats[kRtcwStatMaxHealth]);
  until = std::min(until, kFullStaminaMs);
}

}  // namespace

int32_t rtcw_sp_found_rounds(int32_t weapon, double chance) {
  constexpr int32_t kFewest = 4;
  return kFewest + int32_t(chance * (rtcw_sp_weapon(weapon).clip_most - kFewest));
}

void rtcw_sp_add_rounds(RtcwPlayerState& ps, int32_t weapon, int32_t count, bool load) {
  const int32_t kind = rtcw_sp_ammo_slot(weapon);
  int32_t& carried = ps.ammo[kind];
  carried += count;
  if (a_charge(kind)) hold(ps, kind);
  const bool alone = all_in_clip(kind);
  if (load || alone) {
    int32_t& clip = ps.ammo_clip[rtcw_sp_clip_slot(weapon)];
    const int32_t moved = std::min(rtcw_sp_weapon(weapon).clip_most - clip, carried);
    clip += moved;
    carried -= moved;
  }
  carried = alone ? 0 : std::min(carried, rtcw_sp_weapon(kind).ammo_most);
}

bool rtcw_sp_wants(const RtcwOffer& o, const RtcwPlayerState& ps) {
  const RtcwSpItem& item = *o.item;
  switch (item.kind) {
    case kRtcwItemWeapon:
      return !holds(ps, item.tag) || room_for(ps, item.ammo_of);
    case kRtcwItemAmmo:
      return room_for(ps, rtcw_sp_ammo_slot(item.tag));
    case kRtcwItemArmor:
      return ps.stats[kRtcwStatArmor] < kRtcwFullArmour;
    case kRtcwItemHealth:
      return o.helpings != kRtcwItemSpent &&
             ps.stats[kRtcwStatHealth] < ps.stats[kRtcwStatMaxHealth];
    case kRtcwItemPowerup:
      return o.helpings != kRtcwItemSpent && ps.powerups[kRtcwPowerNofatigue] != kFullStaminaMs;
    case kRtcwItemHoldable:
    case kRtcwItemKey:
    case kRtcwItemTreasure:
    case kRtcwItemClipboard:
      return true;
    case kRtcwItemBad:
    case kRtcwItemTeam:
      break;
  }
  return false;
}

void rtcw_sp_take(const RtcwOffer& o, RtcwPlayerState& ps, core::Rng& dice) {
  const RtcwSpItem& item = *o.item;
  switch (item.kind) {
    case kRtcwItemWeapon:
      take_weapon(o, ps, dice);
      break;
    case kRtcwItemAmmo: {
      const int32_t own = by_skill(o) != 0 ? by_skill(o) : item.quantity;
      rtcw_sp_add_rounds(ps, item.tag, o.count != 0 ? o.count : own, false);
      break;
    }
    case kRtcwItemArmor:
      ps.stats[kRtcwStatArmor] =
          std::min(ps.stats[kRtcwStatArmor] + item.quantity, kRtcwFullArmour);
      break;
    case kRtcwItemHealth:
      take_health(o, ps);
      break;
    case kRtcwItemPowerup:
      take_power(o, ps);
      break;
    case kRtcwItemHoldable:
      ps.holdable[item.tag] += item.by_skill[0] != 0 ? item.by_skill[0] : 1;
      ps.stats[kRtcwStatHoldable] |= 1 << item.tag;
      break;
    case kRtcwItemKey:
      ps.stats[kRtcwStatKeys] |= 1 << item.tag;
      break;
    case kRtcwItemTreasure:
    case kRtcwItemClipboard:
    case kRtcwItemBad:
    case kRtcwItemTeam:
      break;
  }
}

}  // namespace ge::classic
