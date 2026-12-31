// QUAKE III ARENA'S ITEM TABLE: every thing a player picks up, in the order the game numbers
// them (Team Arena's table is the same with its own rows after the base game's: `team_arena`).
// The number is shared: a map's entity is found by its class name, an item entity's state
// carries its row's index as its model index, a player state's holdable stat is a row's index,
// and a pickup's event carries it. Row 0 is no item. A row says what kind of thing it is, how
// much it gives (`quantity`: a weapon's or an ammo box's rounds, an armour's or a health's
// points, a power's or a holdable's seconds) and which one of its kind (`tag`: the weapon, the
// power, the holdable), then the files it wears.
//
// ge:summary Quake III Arena's item table: class name, kind, amount and tag by shared index
// ge:keywords q3 q3-items item-table classname pickup quantity item-kind tag holdable powerup
// ge:keywords weapon ammo armor health team-flag model-index q3_items q3_find_item
// ge:keywords team-arena neutral-flag persistent-powerup kamikaze nailgun chaingun prox-launcher
// ge:skill classic shooter
// ge:test tests/classic_q3_move_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace ge::classic {

enum Q3ItemKind : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kQ3ItemBad = 0,
  kQ3ItemWeapon,
  kQ3ItemAmmo,
  kQ3ItemArmor,
  kQ3ItemHealth,
  kQ3ItemPowerup,   // on at once, by a timer
  kQ3ItemHoldable,  // carried and used once
  kQ3ItemPersistantPowerup,
  kQ3ItemTeam,  // a flag
};

struct Q3Item {
  std::string_view class_name;   // a map entity's class
  std::string_view pickup_name;  // what a player reads on picking it up
  Q3ItemKind kind = kQ3ItemBad;
  int32_t tag = 0;       // the Q3Weapon, Q3Powerup or Q3Holdable it is
  int32_t quantity = 0;  // rounds, points or seconds
  std::string_view pickup_sound;
  std::string_view icon;
  std::string_view models[2];    // the world model and the second one drawn with it, or empty
  std::string_view more_sounds;  // other sounds it plays, space separated
};

// The table; [0] is no item. With `team_arena`, Team Arena's: every base row at its own number,
// then the pack's holdables, ammo, persistent powerups, neutral flag, cubes and weapons.
std::span<const Q3Item> q3_items(bool team_arena = false);

// The row of a map entity's class, or 0.
int32_t q3_find_item(std::string_view class_name, bool team_arena = false);
// The row of `kind`'s item with `tag` (a weapon's item, a power's, a holdable's), or 0.
int32_t q3_find_item(Q3ItemKind kind, int32_t tag, bool team_arena = false);

// The holdable a player state's holdable stat names (a row's index), or kQ3HoldNone.
int32_t q3_holdable_of(int32_t item_index);
// The persistent power a player state's persistent stat names (a row's index), or kQ3PowerNone.
int32_t q3_persistent_of(int32_t item_index);

}  // namespace ge::classic
