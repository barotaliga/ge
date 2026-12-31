// What taking an item does to the one who takes it, in Return to Castle Wolfenstein's single
// player: whether it is of any use to them, and what it gives. Pure, over the player's state.
//
// - **Whether it is taken** (`rtcw_sp_wants`): a weapon already held only when its rounds are not
//   full; rounds, armour (100 is full) and health when there is room; the stamina drinks until a
//   minute of it is banked; everything else always. What is used up (a plate) never.
// - **A weapon** brings between four rounds and its clip, by chance, unless the map says how many
//   (a negative count: none). New to the hands, it comes loaded. A second colt makes a pair, and
//   a rifle and its scope come together.
// - **Grenades, dynamite, the tesla's and the flamethrower's charge** are held in the weapon alone.
// - **A meal** is eaten in helpings: the first gives by the skill, the last a fixed bite.
//
// ge:summary Return to Castle Wolfenstein's single player pickups: whether an item is taken and
// ge:summary what it gives
// ge:keywords rtcw pickup item weapon ammo health armor stamina holdable key give grab
// ge:keywords rtcw_sp_wants rtcw_sp_take
// ge:skill shooter classic
// ge:test tests/rtcw_game_items_test.cpp
#pragma once

#include <cstdint>

#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace ge::classic {

// The helpings of an item that is used up but stays to be seen.
inline constexpr int32_t kRtcwItemSpent = 512;
// What the player is full at: armour, and the health the levels start them with.
inline constexpr int32_t kRtcwFullArmour = 100, kRtcwFullHealth = 100;

struct RtcwOffer {
  const RtcwSpItem* item = nullptr;
  int32_t helpings = 0;  // left, of what is taken a part at a time (0: all at once)
  int32_t count = 0;     // the map's own amount (0: the item's)
  int32_t skill = 0;
  int32_t now = 0;  // level ms
};

// The rounds that come with a found `weapon` the map gives no count for, by `chance` (0..1).
int32_t rtcw_sp_found_rounds(int32_t weapon, double chance);

bool rtcw_sp_wants(const RtcwOffer& offer, const RtcwPlayerState& ps);
void rtcw_sp_take(const RtcwOffer& offer, RtcwPlayerState& ps, core::Rng& dice);

// `count` rounds for `weapon`: into its clip as far as they go when `load`, the rest carried, up to
// the most of their kind.
void rtcw_sp_add_rounds(RtcwPlayerState& ps, int32_t weapon, int32_t count, bool load);

}  // namespace ge::classic
