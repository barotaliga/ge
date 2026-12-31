// WHAT A PLAYER GETS OF THE THINGS LYING ABOUT IN RETURN TO CASTLE WOLFENSTEIN'S MULTIPLAYER.
//
// - A two-handed gun: a soldier takes any, a lieutenant only the machine pistols, and only with
//   none in hand. Medics and engineers take only the kind they hold. It comes with the rounds it
//   was let go with: straight into the clip of a gun not held, else to those carried.
// - The ammo pack, by anybody: a hand grenade up to the class's most (soldier 4, engineer 8,
//   others 1), a clip for the side's pistol up to four, and one for the two-handed gun up to
//   three; a flamethrower's tank is filled.
// - Health, short of the player's most: the pack heals 20; the small one and the great one go up
//   to twice the most.
// - The other side's objective, or one's own lying where it was let go.
// - Ammunition while its kind is short, armour up to twice the most health, powers always.
//
// ge:summary Return to Castle Wolfenstein's multiplayer pickups: who wants what, what it gives
// ge:keywords rtcw multiplayer pickup health-pack ammo-pack two-handed class objective flag
// ge:keywords rtcw_mp_wants rtcw_mp_take rtcw_mp_two_handed
// ge:skill shooter classic
// ge:test tests/rtcw_mp_items_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace ge::classic {

struct RtcwMpOffer {
  const RtcwSpItem* item = nullptr;
  int32_t helpings = 0;  // left, of what is taken a part at a time (0: all at once)
  int32_t count = 0;     // the map's own amount, or the rounds in a gun let go (0: the item's)
  bool let_go = false;   // it was somebody's: `count` is what it holds, 0 too
  int32_t skill = 3;     // the server's, 1 to 5
  int32_t now = 0;       // level ms
};

// The guns that take both hands, of which a player holds one.
std::span<const int32_t> rtcw_mp_two_handed();
// The one `ps` holds, 0 for none.
int32_t rtcw_mp_gun_held(const RtcwPlayerState& ps);

bool rtcw_mp_wants(const RtcwMpOffer& offer, const RtcwPlayerState& ps);
// The gift of all but the objective, which is the match's to give.
void rtcw_mp_take(const RtcwMpOffer& offer, RtcwPlayerState& ps);

}  // namespace ge::classic
