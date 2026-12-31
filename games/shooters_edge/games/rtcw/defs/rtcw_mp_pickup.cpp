// Return to Castle Wolfenstein's multiplayer pickups (rtcw_mp_pickup.hpp).
//
// ge:summary Return to Castle Wolfenstein's multiplayer pickups: the wants, and each kind's gift
// ge:keywords rtcw multiplayer pickup health ammo gun armour power objective class-limit
// ge:skill shooter classic
// ge:test tests/rtcw_mp_items_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_mp_pickup.hpp"

#include <algorithm>
#include <array>

#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_pickup.hpp"

namespace ge::classic {

namespace {

constexpr std::array<int32_t, 8> kTwoHanded = {
    kRtcwMpWeaponMp40,   kRtcwMpWeaponThompson,    kRtcwMpWeaponSten,  kRtcwMpWeaponMauser,
    kRtcwMpWeaponGarand, kRtcwMpWeaponPanzerfaust, kRtcwMpWeaponVenom, kRtcwMpWeaponFlamethrower};
constexpr int32_t kAxisTeam = 1, kKeptTeam = 3, kSecondMs = 1000;

uint32_t bit_of(int32_t weapon) { return 1U << (weapon % 32); }

bool holds(const RtcwPlayerState& ps, int32_t weapon) {
  return (uint32_t(ps.weapons[weapon / 32]) & bit_of(weapon)) != 0;
}

void hold(RtcwPlayerState& ps, int32_t weapon) {
  int32_t& word = ps.weapons[weapon / 32];
  word = int32_t(uint32_t(word) | bit_of(weapon));
}

// Small health and the great one, which go past a player's most.
bool goes_past(const RtcwSpItem& item) { return item.quantity == 5 || item.quantity == 100; }

int32_t amount_of(const RtcwMpOffer& o) { return o.item->by_skill[std::clamp(o.skill, 1, 4) - 1]; }

bool wants_gun(const RtcwSpItem& item, const RtcwPlayerState& ps) {
  if (item.tag == kRtcwMpWeaponAmmo) return true;
  switch (ps.stats[kRtcwStatPlayerClass]) {
    case kRtcwMpMedic:
    case kRtcwMpEngineer:
      return holds(ps, item.tag);
    case kRtcwMpLieutenant:
      if (item.tag != kRtcwMpWeaponMp40 && item.tag != kRtcwMpWeaponThompson &&
          item.tag != kRtcwMpWeaponSten)
        return false;
      break;
    default:
      break;
  }
  return std::ranges::find(kTwoHanded, item.tag) != kTwoHanded.end() && rtcw_mp_gun_held(ps) == 0;
}

// Its own side's objective is of interest only where it does not belong, or to who has the
// other's in hand.
bool wants_objective(const RtcwMpOffer& o, const RtcwPlayerState& ps) {
  const bool axis = ps.persistant[kKeptTeam] == kAxisTeam;
  const int32_t own = axis ? kRtcwMpPowerRedflag : kRtcwMpPowerBlueflag;
  const int32_t other = axis ? kRtcwMpPowerBlueflag : kRtcwMpPowerRedflag;
  return o.item->tag == other || (o.item->tag == own && (o.let_go || ps.powerups[other] != 0));
}

void add_clips(int32_t& carried, int32_t clip, int32_t clips) {
  carried = std::min(carried + clip, clip * clips);
}

void take_pack(RtcwPlayerState& ps) {
  constexpr int32_t kPistolClips = 4, kGunClips = 3;
  const bool axis = ps.persistant[kKeptTeam] == kAxisTeam;
  const int32_t play_as = ps.stats[kRtcwStatPlayerClass];
  const int32_t most = play_as == kRtcwMpSoldier ? 4 : play_as == kRtcwMpEngineer ? 8 : 1;
  const int32_t grenade = axis ? kRtcwMpWeaponGrenadeLauncher : kRtcwMpWeaponGrenadePineapple;
  int32_t& grenades = ps.ammo_clip[rtcw_mp_weapon(grenade).clip_of];
  if (grenades < most) ++grenades;
  hold(ps, grenade);
  const RtcwMpWeaponRow& pistol = rtcw_mp_weapon(axis ? kRtcwMpWeaponLuger : kRtcwMpWeaponColt);
  add_clips(ps.ammo[pistol.ammo_of], pistol.clip_most, kPistolClips);
  const int32_t gun = rtcw_mp_gun_held(ps);
  if (gun == 0) return;
  const RtcwMpWeaponRow& row = rtcw_mp_weapon(gun);
  if (gun == kRtcwMpWeaponFlamethrower)
    ps.ammo_clip[row.ammo_of] = row.clip_most;
  else
    add_clips(ps.ammo[row.ammo_of], row.clip_most, kGunClips);
}

// Rounds to those carried; what is thrown goes straight to hand.
void add_rounds(RtcwPlayerState& ps, int32_t weapon, int32_t rounds) {
  const RtcwMpWeaponRow& row = rtcw_mp_weapon(weapon);
  int32_t& carried = ps.ammo[row.ammo_of];
  int32_t& clip = ps.ammo_clip[row.clip_of];
  carried += rounds;
  const bool dynamite =
      row.ammo_of == kRtcwMpWeaponDynamite || row.ammo_of == kRtcwMpWeaponDynamite2;
  if (dynamite || row.ammo_of == kRtcwMpWeaponGrenadeLauncher ||
      row.ammo_of == kRtcwMpWeaponGrenadePineapple) {
    hold(ps, dynamite ? int32_t(kRtcwMpWeaponDynamite) : row.ammo_of);
    const int32_t moved = std::min(row.clip_most - clip, carried);
    clip += moved;
    carried -= moved;
  }
  carried = std::min(carried, rtcw_mp_weapon(row.ammo_of).ammo_most - clip);
}

void take_gun(const RtcwMpOffer& o, RtcwPlayerState& ps) {
  const int32_t gun = o.item->tag;
  if (gun == kRtcwMpWeaponAmmo) return take_pack(ps);
  const int32_t rounds = o.let_go || o.count != 0 ? std::max(o.count, 0) : o.item->quantity;
  if (holds(ps, gun)) {
    add_rounds(ps, gun, rounds);
  } else {
    ps.ammo_clip[rtcw_mp_weapon(gun).clip_of] = rounds;
  }
  hold(ps, gun);
  // The rifle and its scope are one gun.
  if (gun == kRtcwMpWeaponMauser) hold(ps, kRtcwMpWeaponSniperrifle);
  if (gun == kRtcwMpWeaponSniperrifle) hold(ps, kRtcwMpWeaponMauser);
}

void take_health(const RtcwMpOffer& o, RtcwPlayerState& ps) {
  int32_t& health = ps.stats[kRtcwStatHealth];
  const int32_t most = ps.stats[kRtcwStatMaxHealth] * (goes_past(*o.item) ? 2 : 1);
  const int32_t heals = o.count != 0 ? o.count : o.helpings == 1 ? o.item->quantity : amount_of(o);
  health = std::min(health + heals, most);
}

void take_power(const RtcwMpOffer& o, RtcwPlayerState& ps) {
  constexpr int32_t kBrandyHeals = 10;
  int32_t& until = ps.powerups[o.item->tag];
  if (until == 0 && o.item->tag != kRtcwMpPowerNofatigue) until = o.now - o.now % kSecondMs;
  until += (o.count != 0 ? o.count : o.item->quantity) * kSecondMs;
  if (o.item->class_name != "item_stamina_brandy") return;
  int32_t& health = ps.stats[kRtcwStatHealth];
  health = std::min(health + kBrandyHeals, ps.stats[kRtcwStatMaxHealth]);
}

}  // namespace

std::span<const int32_t> rtcw_mp_two_handed() { return kTwoHanded; }

int32_t rtcw_mp_gun_held(const RtcwPlayerState& ps) {
  for (const int32_t gun : kTwoHanded)
    if (holds(ps, gun)) return gun;
  return 0;
}

bool rtcw_mp_wants(const RtcwMpOffer& o, const RtcwPlayerState& ps) {
  const RtcwSpItem& item = *o.item;
  const int32_t most = ps.stats[kRtcwStatMaxHealth];
  switch (item.kind) {
    case kRtcwItemWeapon:
      return wants_gun(item, ps);
    case kRtcwItemAmmo: {
      const int32_t kind = rtcw_mp_weapon(item.tag).ammo_of;
      return ps.ammo[kind] < rtcw_mp_weapon(kind).ammo_most;
    }
    case kRtcwItemArmor:
      return ps.stats[kRtcwStatArmor] < 2 * most;
    case kRtcwItemHealth:
      return o.helpings != kRtcwItemSpent &&
             ps.stats[kRtcwStatHealth] < most * (goes_past(item) ? 2 : 1);
    case kRtcwItemPowerup:
      return o.helpings != kRtcwItemSpent;
    case kRtcwItemTeam:
      return wants_objective(o, ps);
    case kRtcwItemHoldable:
    case kRtcwItemKey:
    case kRtcwItemTreasure:
    case kRtcwItemClipboard:
      return true;
    case kRtcwItemBad:
      break;
  }
  return false;
}

void rtcw_mp_take(const RtcwMpOffer& o, RtcwPlayerState& ps) {
  const RtcwSpItem& item = *o.item;
  switch (item.kind) {
    case kRtcwItemWeapon:
      take_gun(o, ps);
      break;
    case kRtcwItemAmmo:
      add_rounds(ps, item.tag,
                 o.count != 0        ? o.count
                 : amount_of(o) != 0 ? amount_of(o)
                                     : item.quantity);
      break;
    case kRtcwItemArmor:
      ps.stats[kRtcwStatArmor] =
          std::min(ps.stats[kRtcwStatArmor] + item.quantity, 2 * ps.stats[kRtcwStatMaxHealth]);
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
    default:
      break;
  }
}

}  // namespace ge::classic
