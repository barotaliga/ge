// RETURN TO CASTLE WOLFENSTEIN'S SINGLE PLAYER ITEM TABLE: every thing a player picks up, in the
// order the game numbers them. The number is shared: a map's entity is found by its exact class
// name, an item entity's state carries its row's index as its model index, a player state's
// holdable stat is a row's index, and a pickup's event carries it. Row 0 is no item.
//
// A row says what kind of thing it is, how much it gives (`quantity`: a weapon's rounds, a
// treasure's worth, a holdable's uses; health, ammo and stamina give `by_skill[skill]` instead,
// by the game's skill 0 to 3), which one of its kind (`tag`: the weapon, the power, the holdable,
// the key), the weapon whose ammunition it fills and the weapon whose clip it fills (`ammo_of`,
// `clip_of`: the luger's for every 9mm weapon, the colt's for every .45, the mauser's for the
// 7.92mm), then the files it wears. One row is never spawned (its class begins NOT_: the garand,
// carried only by name), and the flags spawn only in the team games.
//
// ge:summary Return to Castle Wolfenstein's single player item table by shared index, and lookups
// ge:keywords rtcw rtcw-items item-table classname pickup quantity item-kind tag holdable powerup
// ge:keywords weapon ammo armor health treasure clipboard key binoculars stamina wine book skill
// ge:keywords rtcw_sp_items rtcw_sp_find_item model-index pickup-name
// ge:skill classic shooter
// ge:test tests/rtcw_sp_items_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace ge::classic {

enum RtcwItemKind : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kRtcwItemBad = 0,
  kRtcwItemWeapon = 1,
  kRtcwItemAmmo = 2,
  kRtcwItemArmor = 3,
  kRtcwItemHealth = 4,
  kRtcwItemPowerup = 5,   // on at once, for a while
  kRtcwItemHoldable = 6,  // carried and used later
  kRtcwItemKey = 7,
  kRtcwItemTreasure = 8,   // counted for the level's tally
  kRtcwItemClipboard = 9,  // picked up, it opens a page
  kRtcwItemTeam = 10,      // a flag
};

enum RtcwPower : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kRtcwPowerNone = 0,
  kRtcwPowerQuad = 1,
  kRtcwPowerBattlesuit = 2,
  kRtcwPowerHaste = 3,
  kRtcwPowerInvis = 4,
  kRtcwPowerRegen = 5,
  kRtcwPowerFlight = 6,
  kRtcwPowerInvulnerable = 7,
  kRtcwPowerNofatigue = 8,  // stamina that does not run down
  kRtcwPowerRedflag = 9,
  kRtcwPowerBlueflag = 10,
  kRtcwPowerBall = 11,
  kRtcwPowerCount = 12,
};

enum RtcwHoldable : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kRtcwHoldNone = 0,
  kRtcwHoldWine = 1,
  kRtcwHoldStamina = 2,
  kRtcwHoldBook1 = 3,
  kRtcwHoldBook2 = 4,
  kRtcwHoldBook3 = 5,
  kRtcwHold11 = 6,
  kRtcwHold12 = 7,
  kRtcwHold13 = 8,
  kRtcwHold14 = 9,
  kRtcwHoldCount = 10,
};

enum RtcwKey : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kRtcwKeyNone = 0,
  kRtcwKeyBinocs = 1,
  kRtcwKeyCount = 2,
  // a mover's lock, past the keys a player can carry
  kRtcwKeyUnlockedEnt = 3,
  kRtcwKeyLockedTarget = 4,
  kRtcwKeyLockedEnt = 5,
  kRtcwKeyLockedTriggered = 6,
};

struct RtcwSpItem {
  std::string_view class_name;   // a map entity's class, matched exactly
  std::string_view pickup_name;  // what a player reads on picking it up; scripts give by it
  RtcwItemKind kind = kRtcwItemBad;
  int32_t tag = 0;       // the RtcwWeapon, RtcwPower, RtcwHoldable or RtcwKey it is
  int32_t quantity = 0;  // rounds, worth or uses (see the header)
  int32_t ammo_of = 0;   // the weapon whose ammunition it fills
  int32_t clip_of = 0;   // the weapon whose clip it fills
  int32_t by_skill[4] = {};
  std::string_view pickup_sound;
  std::string_view icon;
  std::string_view ammo_icon;
  std::string_view models[3];  // the world model, then the ones a weapon or a half-eaten meal shows
  std::string_view more_sounds;  // other sounds it plays, space separated
};

// The table; [0] is no item.
std::span<const RtcwSpItem> rtcw_sp_items();

// The row of a map entity's class (exact match), or 0.
int32_t rtcw_sp_find_item(std::string_view class_name);
// The row whose pickup name is `name` (any case), or 0.
int32_t rtcw_sp_find_item_by_pickup(std::string_view name);
// The same, then by class name (any case): what a script's give actions accept.
int32_t rtcw_sp_find_item_by_name(std::string_view name);
// The weapon's item (the last row tagged with it), or 0.
int32_t rtcw_sp_find_weapon_item(int32_t weapon);
// The slot of a player state's `ammo` and `ammo_clip` lists that weapon's rounds and clip are
// counted in (its item's `ammo_of` and `clip_of`); 0 for a weapon with no item.
int32_t rtcw_sp_ammo_slot(int32_t weapon);
int32_t rtcw_sp_clip_slot(int32_t weapon);
// The first powerup or flag with `power`, holdable with `holdable`, key with `key`, or ammo
// filling `weapon`'s ammunition; 0 when none.
int32_t rtcw_sp_find_power_item(int32_t power);
int32_t rtcw_sp_find_holdable_item(int32_t holdable);
int32_t rtcw_sp_find_key_item(int32_t key);
int32_t rtcw_sp_find_ammo_item(int32_t weapon);

}  // namespace ge::classic
