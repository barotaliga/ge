// ANOTHER GAME'S ITEMS IN THIS GAME'S PLACES (classic remix, the server's `sv_wear`): what the
// health, the armour, the ammunition and the weapons that lie about give and how they look while
// Quake's, Quake II's or Quake III Arena's weapons are worn (rtcw_worn_arms.hpp). The server, the
// window and the words on the screen all read this one table.
//
// WHICH ITEM STANDS FOR WHICH goes by the part it plays:
//
//   lying about                q1                 q2                 q3
//   small health               15                 stimpack, 2        5
//   health, a meal             25                 medium, 10         25
//   large health               25                 large, 25          50
//   the armoured helmet        green armour       jacket armour      armour
//   a flak jacket              red armour         body armour        heavy armour
//   a box of ammunition        a box of what the weapon that burns it fires as
//   a weapon                   the weapon it fires as, with the rounds it is found with
//
// Health on a wall, the stamina drinks, dynamite, holdable things, keys, papers and treasure stay
// what they are, and so does a match's gun: it is found with what its last owner left in it.
//
// - **Armour** goes by the worn game's own rule, on a player alone: Quake's better one replaces the
//   worn, Quake II's joins it at its worth, Quake III Arena's goes onto one count. Its tier is kept
//   in `kRtcwStatWornArmour`; armour from before the wearing, or a level's script, counts as the
//   weakest.
// - **Ammunition** is one count, the clip's and what is carried, up to the worn game's most. Two
//   weapons that burn the same share it, whatever each fires as: the box is the submachine gun's
//   and the plain rifle's.
// - **A meal** is eaten whole.
// - **A match's packs**: the medic's heals as plain health does; the lieutenant's holds a box for
//   the gun and one for the pistol, and this game's one grenade.
//
// ge:summary Other games' health, armour, ammunition and found weapons in this game's item places
// ge:keywords rtcw classic-remix sv_wear cr_items worn-items rtcwwornitem rtcw_worn_item
// ge:keywords armour-tier stimpack ammo-box found-rounds item-looks health-box
// ge:skill classic shooter
// ge:test tests/rtcw_worn_items_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "core/prng.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/defs/rtcw_state.hpp"
#include "shooters_edge/rtcw/defs/rtcw_worn_arms.hpp"

namespace ge::classic {

// The tier of the worn game's armour a player has on (1 the weakest; 0: none, or this game's own).
inline constexpr int kRtcwStatWornArmour = 15;

enum class RtcwWornGift : uint8_t { kHealth, kArmour, kRounds, kWeapon, kPack };

struct RtcwWornItem {
  RtcwWornGift gift = RtcwWornGift::kHealth;
  int32_t amount = 0;      // points or rounds
  int32_t past = 0;        // health goes past the player's own most, up to this (0: it does not)
  int32_t tier = 0;        // armour's
  int32_t most = 0;        // the rounds of it that are carried
  std::string_view model;  // empty: it looks like the weapon that is worn, or like itself
  std::string_view sound;
  int32_t skin = 0;    // which of the model's pictures
  float lift = 0;      // how far its middle stands over the floor
  bool turns = false;  // round and round
};

// What the release's item `row` is while `worn` is; null: itself.
const RtcwWornItem* rtcw_worn_item(const RtcwWorn* worn, int32_t row);
// This game's weapon that a `kWeapon` row gives.
int32_t rtcw_worn_item_weapon(const RtcwWorn* worn, int32_t row);

struct RtcwWornOffer {
  const RtcwWorn* worn = nullptr;
  int32_t row = 0;       // of the release's items
  int32_t helpings = 0;  // left of a meal, or that it is eaten up
  int32_t count = 0;     // a weapon's own rounds: under 0 none, 0 what it is found with
  bool let_go = false;   // a player dropped it, with `count` rounds left in it
  int32_t now = 0;       // level ms
};

// `ps` takes what lies there; false when it is of no use to it. Only for a row `rtcw_worn_item`
// knows.
bool rtcw_worn_take(const RtcwWornOffer& offer, RtcwPlayerState& ps, core::Rng& dice);

// How much of a blow of `damage` the player's armour takes.
int32_t rtcw_worn_armour_keeps(const RtcwWorn& worn, const RtcwPlayerState& ps, int32_t damage);

}  // namespace ge::classic
