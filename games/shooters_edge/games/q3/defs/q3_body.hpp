// QUAKE III ARENA'S BODY: what a hit, a blast, an item and a second of time do to a player, as
// plain steps over the player state, so Quake III Arena's rules, the client's prediction of a
// pickup and another game's rules giving its players this body (classic remix) all count the same
// way. Header-only; the item table is q3_items.hpp, the weapons q3_arms.hpp.
//
// - **A hit** (`q3_hurt`), in this order: a player's handicap scales what it deals to others;
//   the push is the damage (at most 200) × 1000 / 200 units a second along the blow, given even
//   when nothing is taken, and holds the player's own steering for 2 ms a point (50 to 200); a
//   shield (god mode, a team mate with friendly fire off) takes nothing; the battle suit takes
//   nothing from a blast or a fall and half of anything else; one's own blow is halved (after the
//   push, which is why a rocket jump costs little and lifts fully); at least 1 is dealt; armour
//   takes 0.66 of it, rounded up, while it lasts.
// - **A blast** (`q3_blast_points`): the damage falls off evenly from the middle to nothing at
//   the radius, by the distance to the nearest point of the target's box; the push comes from 24
//   units below the target's place, so a blast at one's feet lifts.
// - **An item** (`q3_can_grab`, `q3_pick_up`): ammunition up to 200; armour and the small and
//   mega health up to twice the player's most health, other health up to it; a weapon always,
//   topping its ammunition up to the weapon's amount (one round if already above it; the full
//   amount when dropped by a player or in team deathmatch); a timed power adds its seconds to
//   what is left; one holdable at a time. Each answers the seconds until the item returns.
//   Team Arena's persistent powers: one at a time, and only by the side the map gives it to;
//   it stays with the taker until he dies (it never comes back by time). The scout takes no
//   armour; under the guard armour and health stop at the player's most.
// - **A second** (`q3_second`): health above the most drains by 1, armour above it too; the
//   regeneration power instead adds 15 up to 1.1 × the most, then 5 up to twice it. The guard
//   regenerates the same way toward half the most (which it doubled).
// - **A spawn** (`q3_spawn_loadout`): the gauntlet and the machinegun with 100 rounds (50 in team
//   deathmatch), health 25 above the most.
//
// ge:summary Quake III Arena's body: a hit's take, push and armour, blasts, pickups, the second
// ge:keywords q3 q3-body damage knockback push armour armor-protection battle-suit handicap
// ge:keywords self-damage rocket-jump blast radius-damage pickup can-grab respawn-times ammo-cap
// ge:keywords health-cap regeneration decay spawn-loadout q3_hurt q3_pick_up q3_second
// ge:skill classic shooter
// ge:test tests/classic_q3_body_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "shooter/vec.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_state.hpp"
#include "shooters_edge/games/q3/defs/q3_worn_items.hpp"

namespace ge::classic {

// How a blow was dealt.
inline constexpr int32_t kQ3BlowBlast = 1,  // by a blast, not a direct hit
    kQ3BlowPastArmour = 2,                  // armour takes none of it
    kQ3BlowNoPush = 4,
                         kQ3BlowPastShields = 8;  // god mode and friendly fire rules do not stop it

inline constexpr float kQ3ArmourTakes = 0.66f;
inline constexpr int32_t kQ3PushMost = 200;  // damage counted toward the push
inline constexpr float kQ3PushScale = 1000;  // a server setting
inline constexpr float kQ3PushMass = 200;
inline constexpr float kQ3BlastLift = 24;
inline constexpr int32_t kQ3FallMedium = 5, kQ3FallFar = 10;  // a hard landing's damage

struct Q3Blow {
  int32_t damage = 0;
  int32_t flags = 0;  // kQ3Blow…
  int32_t means = kQ3MeansUnknown;
  bool aimed = false;            // it came from a direction
  ge::shooter::Vec3f dir;        // any length
  bool by_self = false;          // the one hurt dealt it
  bool by_other_player = false;  // another player dealt it: that player's handicap scales it
  int32_t dealer_max_health = 100;
  int32_t push_most = kQ3PushMost;  // damage counted toward the push at most (0: all of it)
  int32_t knock = -1;  // the points the push counts in the damage's place (below 0: the damage)
};

// What the rules know of the one hurt beyond its player state.
struct Q3Target {
  bool noclip = false;                // nothing reaches it, not even the push
  bool no_knockback = false;          // it is not pushed (a corpse)
  bool shielded = false;              // god mode, or a team mate with friendly fire off
  const Q3WornItems* worn = nullptr;  // another game's things worn (classic remix): its armour
};

struct Q3Hurt {
  int32_t take = 0;     // health to lose
  int32_t armour = 0;   // armour spent (already taken from the player state)
  int32_t push = 0;     // the damage counted toward the push
  bool suit = false;    // the battle suit took part: its sound plays
  bool landed = false;  // false: nothing was taken
};

// The blow dealt to the player `ps`: its velocity pushed, its armour spent, and what to take
// from its health.
inline Q3Hurt q3_hurt(Q3PlayerState& ps, const Q3Blow& blow, Q3Target target = {},
                      float push_scale = kQ3PushScale) {
  Q3Hurt out;
  if (target.noclip) return out;
  int32_t damage = blow.damage;
  int32_t flags = blow.flags;
  if (blow.by_other_player) damage = damage * blow.dealer_max_health / 100;

  ge::shooter::Vec3f dir = blow.dir;
  if (blow.aimed)
    ge::shooter::normalize(dir);
  else
    flags |= kQ3BlowNoPush;

  int32_t push = blow.knock >= 0                                 ? blow.knock
                 : blow.push_most > 0 && damage > blow.push_most ? blow.push_most
                                                                 : damage;
  if (target.no_knockback || (flags & kQ3BlowNoPush)) push = 0;
  if (push) {
    const ge::shooter::Vec3f kick = dir * (push_scale * static_cast<float>(push) / kQ3PushMass);
    ps.velocity[0] += kick.x;
    ps.velocity[1] += kick.y;
    ps.velocity[2] += kick.z;
    if (!ps.move_time) {
      int32_t hold = push * 2;
      if (hold < 50) hold = 50;
      if (hold > 200) hold = 200;
      ps.move_time = hold;
      ps.move_flags |= kQ3MfTimeKnockback;
    }
  }
  out.push = push;

  if (!(flags & kQ3BlowPastShields) && target.shielded) return out;

  if (ps.powerups[kQ3PowerBattleSuit]) {
    out.suit = true;
    if ((flags & kQ3BlowBlast) || blow.means == kQ3MeansFalling) return out;
    damage = static_cast<int32_t>(static_cast<float>(damage) * 0.5f);
  }
  if (blow.by_self) damage = static_cast<int32_t>(static_cast<float>(damage) * 0.5f);
  if (damage < 1) damage = 1;

  int32_t save = 0;
  if (!(flags & kQ3BlowPastArmour)) {
    // Another game's armour takes its tier's share; it is gone once its count is.
    const int32_t tier = ps.stats[kQ3StatArmourTier];
    const float share = tier > 0 && target.worn != nullptr
                            ? q3_worn_armour_share(*target.worn, tier)
                            : kQ3ArmourTakes;
    save = static_cast<int32_t>(std::ceil(static_cast<float>(damage) * share));
    if (save >= ps.stats[kQ3StatArmor]) save = ps.stats[kQ3StatArmor];
    ps.stats[kQ3StatArmor] -= save;
    if (ps.stats[kQ3StatArmor] <= 0) ps.stats[kQ3StatArmourTier] = 0;
  }
  out.armour = save;
  out.take = damage - save;
  out.landed = true;
  return out;
}

// The distance from a blast's middle to the nearest point of a box (0 inside it).
inline float q3_blast_distance(ge::shooter::Vec3f origin, ge::shooter::Vec3f box_min,
                               ge::shooter::Vec3f box_max) {
  // From the blast to the box's nearest point; nothing when the blast is inside.
  ge::shooter::Vec3f gap;
  for (int axis = 0; axis < 3; ++axis) {
    const float nearest = std::min(std::max(origin[axis], box_min[axis]), box_max[axis]);
    gap[axis] = std::abs(origin[axis] - nearest);
  }
  return ge::shooter::length(gap);
}

// What a blast of `damage` and `radius` deals at `distance`: -1 out of reach, else the points (0
// at the rim still lands as a blow of 1).
inline int32_t q3_blast_points(float damage, float radius, float distance) {
  if (radius < 1) radius = 1;
  if (distance >= radius) return -1;
  return static_cast<int32_t>(damage * (1.0f - distance / radius));
}

// The direction a blast at `origin` pushes a target at `place`: from below its place.
inline ge::shooter::Vec3f q3_blast_dir(ge::shooter::Vec3f origin, ge::shooter::Vec3f place) {
  ge::shooter::Vec3f dir = place - origin;
  dir.z += kQ3BlastLift;
  return dir;
}

// The seconds until a picked-up item returns.
inline constexpr int32_t kQ3ReturnNever = -1;  // a persistent power: back only when its taker dies
inline constexpr int32_t kQ3ReturnArmour = 25, kQ3ReturnHealth = 35, kQ3ReturnAmmo = 40,
                         kQ3ReturnHoldable = 60, kQ3ReturnMegaHealth = 35, kQ3ReturnPower = 120,
                         kQ3ReturnWeapon = 5, kQ3ReturnWeaponTeam = 30;  // the last two: settings
inline constexpr int32_t kQ3AmmoMost = 200;
// The same of what `as` gives, an item filled as another game's or ours (null: the game's own).
constexpr int32_t q3_ammo_most(const Q3WornItem* as) {
  return as != nullptr && as->most > 0 ? as->most : kQ3AmmoMost;
}
inline constexpr int32_t kQ3SpawnOver = 25;  // health above the most at a spawn and by a medkit
// A power first appears 30 to 60 seconds into a level.
inline constexpr int32_t kQ3PowerFirstSeconds = 45, kQ3PowerFirstSpread = 15;

// Whether a player's box at `ps.origin` touches an item at `item` (ducking is not counted).
inline bool q3_touches_item(const Q3PlayerState& ps, ge::shooter::Vec3f item) {
  // How far the player may stand from the item along each axis, behind and ahead of it.
  constexpr float kReach[3][2] = {{-50, 44}, {-36, 36}, {-36, 36}};
  for (int axis = 0; axis < 3; ++axis) {
    const float apart = ps.origin[axis] - item[axis];
    if (apart < kReach[axis][0] || apart > kReach[axis][1]) return false;
  }
  return true;
}

// Which sides may take a persistent power (its entity's `generic1`, the map's spawn flags).
inline constexpr int32_t kQ3ForRedOnly = 2, kQ3ForBlueOnly = 4;

// Whether the player may pick the item of row `item_index` up; `dropped` tells a flag lying
// where it fell from one at its base; `sides` a persistent power's kQ3For bits; `worn` another
// game's things in the items' places (classic remix, q3_worn_items.hpp). The server's rule and the
// client's prediction of it.
inline bool q3_can_grab(int32_t game_type, int32_t item_index, bool dropped,
                        const Q3PlayerState& ps, int32_t sides = 0,
                        const Q3WornItems* worn = nullptr) {
  const auto items = q3_items(true);  // every base row at its own number, the pack's after
  if (item_index < 1 || item_index >= static_cast<int32_t>(items.size())) return false;
  const Q3Item& item = items[static_cast<size_t>(item_index)];
  const Q3WornItem* as = q3_worn_item(worn, item.class_name);
  const int32_t most = ps.stats[kQ3StatMaxHealth];
  const int32_t held = q3_persistent_of(ps.stats[kQ3StatPersistent]);
  switch (item.kind) {
    case kQ3ItemWeapon:
    case kQ3ItemPowerup:
      return true;
    case kQ3ItemAmmo:
      if (as != nullptr)
        for (const int32_t other : as->also)
          if (other > 0 && ps.ammo[other] < q3_ammo_most(as)) return true;
      return ps.ammo[item.tag] < q3_ammo_most(as);
    case kQ3ItemArmor:
      if (held == kQ3PowerScout) return false;
      if (as != nullptr && as->tier >= 0)
        return q3_worn_armour_take(*worn, ps.stats[kQ3StatArmourTier], ps.stats[kQ3StatArmor], *as)
            .taken;
      return ps.stats[kQ3StatArmor] < (held == kQ3PowerGuard ? most : most * 2);
    case kQ3ItemHealth:
      if (held != kQ3PowerGuard &&
          (as != nullptr ? as->over : (item.quantity == 5 || item.quantity == 100)))
        return ps.stats[kQ3StatHealth] < most * 2;
      return ps.stats[kQ3StatHealth] < most;
    case kQ3ItemPersistantPowerup: {
      if (ps.stats[kQ3StatPersistent]) return false;
      const int32_t team = ps.persistant[kQ3PersTeam];
      if ((sides & kQ3ForRedOnly) && team != kQ3TeamRed) return false;
      return !(sides & kQ3ForBlueOnly) || team == kQ3TeamBlue;
    }
    case kQ3ItemTeam:
      if (game_type == kQ3GameOneFlag) {
        // The one flag always; the other side's flag only while carrying the one flag.
        if (item.tag == kQ3PowerNeutralFlag) return true;
        const int32_t team = ps.persistant[kQ3PersTeam];
        const int32_t theirs = team == kQ3TeamRed    ? kQ3PowerBlueFlag
                               : team == kQ3TeamBlue ? kQ3PowerRedFlag
                                                     : kQ3PowerNone;
        return theirs != kQ3PowerNone && item.tag == theirs && ps.powerups[kQ3PowerNeutralFlag];
      }
      if (game_type == kQ3GameHarvester) return true;  // a cube, whichever side's
      if (game_type != kQ3GameCaptureTheFlag) return false;
      // The other team's flag always; one's own only where it fell, or at its base while
      // carrying the other's (the capture).
      if (ps.persistant[kQ3PersTeam] == kQ3TeamRed)
        return item.tag == kQ3PowerBlueFlag ||
               (item.tag == kQ3PowerRedFlag && (dropped || ps.powerups[kQ3PowerBlueFlag]));
      if (ps.persistant[kQ3PersTeam] == kQ3TeamBlue)
        return item.tag == kQ3PowerRedFlag ||
               (item.tag == kQ3PowerBlueFlag && (dropped || ps.powerups[kQ3PowerRedFlag]));
      return false;
    case kQ3ItemHoldable:
      return ps.stats[kQ3StatHoldable] == 0;
    default:
      return false;
  }
}

// How an item is being picked up.
struct Q3Pickup {
  int32_t count = 0;     // the map's own amount for this item; 0: the table's; below 0: none
  bool dropped = false;  // a player dropped it
  int32_t game_type = kQ3GameFreeForAll;
  int32_t now_ms = 0;  // the level's time
  int32_t weapon_return = kQ3ReturnWeapon, weapon_team_return = kQ3ReturnWeaponTeam;
  const Q3WornItems* worn = nullptr;  // another game's things in the items' places
};

inline void q3_add_ammo(Q3PlayerState& ps, int32_t weapon, int32_t count,
                        int32_t most = kQ3AmmoMost) {
  ps.ammo[weapon] += count;
  if (ps.ammo[weapon] > most) ps.ammo[weapon] = most;
}

// The seconds until an item of `item`'s kind taken from the map is back (kQ3ReturnNever: only when
// its taker dies; 0: not given back this way, a flag); what a client can tell from the pickup
// alone.
inline int32_t q3_return_seconds(const Q3Item& item, const Q3Pickup& how) {
  // By kind, in Q3ItemKind's order: none, weapon (the rules' own), ammo, armour, health (the
  // mega's the same), powerup, holdable, persistent, flag.
  static constexpr std::array<int32_t, 9> kBack = {0,
                                                   0,
                                                   kQ3ReturnAmmo,
                                                   kQ3ReturnArmour,
                                                   kQ3ReturnHealth,
                                                   kQ3ReturnPower,
                                                   kQ3ReturnHoldable,
                                                   kQ3ReturnNever,
                                                   0};
  if (item.kind == kQ3ItemWeapon)
    return how.game_type == kQ3GameTeam ? how.weapon_team_return : how.weapon_return;
  const auto at = size_t(item.kind);
  return at < kBack.size() ? kBack[at] : 0;
}

// The player picks the item of row `item_index` up (after `q3_can_grab`): the state and `health`
// changed, and the seconds until the item returns. 0: not an item given this way (a flag is the
// team rules').
inline int32_t q3_pick_up(Q3PlayerState& ps, int32_t& health, int32_t item_index,
                          const Q3Pickup& how) {
  const auto items = q3_items(true);  // every base row at its own number, the pack's after
  if (item_index < 1 || item_index >= static_cast<int32_t>(items.size())) return 0;
  const Q3Item& item = items[static_cast<size_t>(item_index)];
  const Q3WornItem* as = q3_worn_item(how.worn, item.class_name);
  const int32_t amount = how.count                         ? how.count
                         : as != nullptr && as->amount > 0 ? as->amount
                                                           : item.quantity;
  switch (item.kind) {
    case kQ3ItemWeapon: {
      int32_t rounds = 0;
      if (how.count >= 0) {
        rounds = amount;
        // A weapon lying on the map only tops its ammunition up; a dropped one, and any in team
        // deathmatch, gives its full amount.
        if (!how.dropped && how.game_type != kQ3GameTeam)
          rounds = ps.ammo[item.tag] < rounds ? rounds - ps.ammo[item.tag] : 1;
      }
      ps.stats[kQ3StatWeapons] |= 1 << item.tag;
      q3_add_ammo(ps, item.tag, rounds, q3_ammo_most(as));
      if (item.tag == kQ3GrapplingHook) ps.ammo[item.tag] = -1;
      return q3_return_seconds(item, how);
    }
    case kQ3ItemAmmo:
      q3_add_ammo(ps, item.tag, amount, q3_ammo_most(as));
      if (as != nullptr)
        for (const int32_t other : as->also)
          if (other > 0) q3_add_ammo(ps, other, amount, q3_ammo_most(as));
      return q3_return_seconds(item, how);
    case kQ3ItemArmor: {
      if (as != nullptr && as->tier >= 0) {
        const Q3WornArmour now = q3_worn_armour_take(*how.worn, ps.stats[kQ3StatArmourTier],
                                                     ps.stats[kQ3StatArmor], *as);
        ps.stats[kQ3StatArmourTier] = now.tier;
        ps.stats[kQ3StatArmor] = now.count;
        return q3_return_seconds(item, how);
      }
      const bool guard = q3_persistent_of(ps.stats[kQ3StatPersistent]) == kQ3PowerGuard;
      const int32_t most = ps.stats[kQ3StatMaxHealth] * (guard ? 1 : 2);
      ps.stats[kQ3StatArmor] += as != nullptr && as->amount > 0 ? as->amount : item.quantity;
      if (ps.stats[kQ3StatArmor] > most) ps.stats[kQ3StatArmor] = most;
      return q3_return_seconds(item, how);
    }
    case kQ3ItemHealth: {
      const bool guard = q3_persistent_of(ps.stats[kQ3StatPersistent]) == kQ3PowerGuard;
      const bool over =
          !guard && (as != nullptr ? as->over : (item.quantity == 5 || item.quantity == 100));
      const int32_t most = over ? ps.stats[kQ3StatMaxHealth] * 2 : ps.stats[kQ3StatMaxHealth];
      health += amount;
      if (health > most) health = most;
      ps.stats[kQ3StatHealth] = health;
      return q3_return_seconds(item, how);
    }
    case kQ3ItemPowerup:
      // Timed from the whole second, so several powers' clocks tick together.
      if (!ps.powerups[item.tag]) ps.powerups[item.tag] = how.now_ms - how.now_ms % 1000;
      ps.powerups[item.tag] += amount * 1000;
      return q3_return_seconds(item, how);
    case kQ3ItemHoldable:
      ps.stats[kQ3StatHoldable] = item_index;
      return q3_return_seconds(item, how);
    case kQ3ItemPersistantPowerup:  // what each does to the taker's most is the rules'
      ps.stats[kQ3StatPersistent] = item_index;
      return q3_return_seconds(item, how);
    default:
      return 0;
  }
}

// One second of a living player's time. True when the regeneration power added health (its
// sound plays).
inline bool q3_second(Q3PlayerState& ps, int32_t& health) {
  const int32_t most = ps.stats[kQ3StatMaxHealth];
  // Toward what the health grows back: the guard's half of its doubled most, the regeneration
  // power's whole most; 0: it does not.
  const int32_t grows_to = q3_persistent_of(ps.stats[kQ3StatPersistent]) == kQ3PowerGuard ? most / 2
                           : ps.powerups[kQ3PowerRegeneration]                            ? most
                                                                                          : 0;
  bool regen = false;
  if (grows_to) {
    if (health < grows_to) {
      health += 15;
      const float cap = static_cast<float>(grows_to) * 1.1f;
      if (static_cast<float>(health) > cap) health = static_cast<int32_t>(cap);
      regen = true;
    } else if (health < grows_to * 2) {
      health += 5;
      if (health > grows_to * 2) health = grows_to * 2;
      regen = true;
    }
  } else if (health > most) {
    --health;
  }
  // Another game's armour never drains.
  if (ps.stats[kQ3StatArmor] > most && ps.stats[kQ3StatArmourTier] == 0) --ps.stats[kQ3StatArmor];
  return regen;
}

// What a player spawns with.
inline void q3_spawn_loadout(Q3PlayerState& ps, int32_t& health, int32_t game_type) {
  ps.stats[kQ3StatWeapons] = (1 << kQ3Machinegun) | (1 << kQ3Gauntlet);
  ps.ammo[kQ3Machinegun] = game_type == kQ3GameTeam ? 50 : 100;
  ps.ammo[kQ3Gauntlet] = -1;
  ps.ammo[kQ3GrapplingHook] = -1;
  health = ps.stats[kQ3StatHealth] = ps.stats[kQ3StatMaxHealth] + kQ3SpawnOver;
  ps.weapon = kQ3Machinegun;
  ps.weapon_state = kQ3WeaponReady;
}

}  // namespace ge::classic
