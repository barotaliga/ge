// THE FLAGS A MATCH IS FOUGHT OVER, AS SEEN: a pole's cloth goes up, flies, turns into the other
// side's and comes down. The server tells of a pole only which of these it does; how far along it
// is counts from the moment the player's own game first saw it do so.
//
//   rtcw_poles_seen(view.entities, now_ms, poles);  // each snapshot
//   RtcwPosed p = rtcw_pole_posed(s.frame, now_ms - rtcw_pole_from(poles, s.number));
//
// A pole with no cloth stands on its first frame. Which number is which: `server/rtcw_match_flags`.
//
// ge:summary RtCW's flagpoles drawn: which frames of the pole's model each of its movements shows
// ge:keywords rtcw rtcw_poles flagpole checkpoint reinforcement-flag capture cloth frames client
// ge:skill shooter morph
// ge:test tests/rtcw_poles_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "shooters_edge/games/rtcw/client/rtcw_hung.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"

namespace shooters_edge::client {

// A pole `since_ms` into `movement`, smoothed between the model's frames.
RtcwPosed rtcw_pole_posed(int32_t movement, int32_t since_ms);

struct RtcwPole {
  int32_t entity = 0, movement = 0, from_ms = 0;
};

// When `entity` began what it does; 0 when nothing is known of it.
int32_t rtcw_pole_from(std::span<const RtcwPole> poles, int32_t entity);

// The poles among a multiplayer client's `entities` at `now_ms`, `poles` being those known before.
void rtcw_poles_seen(std::span<const ge::classic::RtcwEntityState> entities, int32_t now_ms,
                     std::vector<RtcwPole>& poles);

}  // namespace shooters_edge::client
