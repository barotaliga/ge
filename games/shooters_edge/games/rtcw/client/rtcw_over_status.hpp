// ANOTHER GAME'S STATUS BAR OVER THIS GAME'S PLAYER (`cr_items`): what he has of the game worn, in
// the words every classic bar reads (hud/status.hpp), so that Quake's, Quake II's or Quake III
// Arena's own bar stands under the view and this game's shows only what the other has no place for
// (the compass, the stamina, what is looked at, the objectives).
//
//   RtcwOverStatus over;                         // kept with the window
//   if (over.step(view, t)) bar.draw(over.status) // t: s, the window's clock
//
// - **Weapons** by the worn game's own names: Quake's by their slots; the others' by the number
//   each has there (`hud::Status::lent`). Two of this game's that wear the same are one, with the
//   rounds of the one that has more, or of the one in the hand.
// - **Armour** has the class of the piece taken; what was on before the wearing counts as the
// least.
// - **What was picked up** by the worn thing's model, for the bars that name it or show it.
//
// ge:summary A worn game's weapons, rounds, armour and pickups told to that game's own status bar
// ge:keywords rtcw classic-remix cr_items worn-over rtcwoverstatus lent-weapons armour-class
// ge:keywords remix-hud status-bar
// ge:skill ui classic
// ge:test tests/rtcw_over_status_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_arms.hpp"
#include "shooters_edge/hud/status.hpp"

namespace shooters_edge::client {

// The number the weapon of that name has in its own game's bar; 0: none of that name.
int32_t rtcw_over_number(std::string_view arm);

struct RtcwOverSeen {
  const ge::classic::RtcwWorn* worn = nullptr;
  ge::classic::RtcwRelease release = ge::classic::RtcwRelease::kSingle;
  const ge::classic::RtcwPlayerState* player = nullptr;
  int32_t time_ms = 0;
  int32_t taken_item = 0, taken_since = 0;  // the row last picked up, and when
};

class RtcwOverStatus {
 public:
  // False: nothing is worn, or the player has a gun of this game's in his hands (a mounted one).
  bool step(const RtcwOverSeen& seen, double t);
  hud::Status status;

 private:
  int32_t client_ = -1, health_ = 0, armour_ = 0, taken_since_ = 0;
};

}  // namespace shooters_edge::client
