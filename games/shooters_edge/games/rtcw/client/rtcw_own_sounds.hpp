// What the watched player's own state sounds as it changes, for no event tells it: the cry at a
// wound, the ticks of a held grenade's fuse, the barrels of the big gun running up and down, a
// power about to end.
//
//   RtcwOwnSounds was;                                        // kept from frame to frame
//   for (const RtcwCue& c : rtcw_own_heard(was, ps, {.time_ms = now, .match = match})) start(c);
//
// `rtcw_match_called` is a match's own: two minutes and half a minute before its time is up, told
// in the words of the player's side, and the winner's music.
//
// The first look at a player, or at another one, tells nothing: it is only kept.
//
// ge:summary Return to Castle Wolfenstein: the sounds of the player's own state as it changes
// ge:keywords rtcw rtcw_own_sounds rtcw_own_heard pain-voice grenade-fuse tick barrel-spin
// ge:keywords powerup-ends rtcw_match_called time-warning victory-music
// ge:skill audio classic shooter
// ge:test tests/rtcw_own_sounds_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "shooters_edge/games/rtcw/client/rtcw_event_sounds.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::client {

struct RtcwOwnSounds {
  int32_t client = -1;
  int32_t time_ms = 0;
  int32_t health = 0;
  int32_t fuse_ms = 0;
  int32_t cried_ms = -10000;
  bool spinning = false;
};

struct RtcwOwnAsk {
  int32_t time_ms = 0;
  bool match = false;
  bool firing_state = false;  // the hands' state is the shooting one
  bool big_gun = false;       // the turning barrels are in the hands
  bool dynamite = false;      // or a stick of dynamite
};

std::vector<RtcwCue> rtcw_own_heard(RtcwOwnSounds& was, const ge::classic::RtcwPlayerState& ps,
                                    const RtcwOwnAsk& ask);

// What a match calls to the player's side by its clock and at its end.
struct RtcwMatchClock {
  int32_t time_ms = 0;      // since the match began
  float limit_minutes = 0;  // 0: none
  int32_t side = 0;         // the player's: 1 the Axis, 2 the Allies
  bool over = false;
  int32_t winner = -1;  // 0 the Axis, 1 the Allies
};
struct RtcwMatchCalls {
  bool two_minutes = false, half_a_minute = false, won = false;  // called already
};
// The file to play now, empty for none.
std::string_view rtcw_match_called(RtcwMatchCalls& was, const RtcwMatchClock& clock);

}  // namespace shooters_edge::client
