// FROM ONE CAMPAIGN LEVEL TO THE NEXT: what the player takes along, and what the clients are told
// as a level is left. Which way it is left, and when, is the mission's (rtcw_campaign.hpp).
//
// - **What he takes** (`rtcw_carry`), when the level's `changelevel` says `persistent`: his health,
//   the weapons he has and the one in his hand, their ammunition and clips, what he holds and what
//   he was keeping count of. The next level gives them back (`rtcw_carried_on`) before its scripts
//   start, when it is the level they were meant for; any other start begins with nothing.
// - **What is told**: the screen's fade as a numbered text (`rtcw_fade_text`: 1 out or 0 in, the
//   level time it starts, how long it takes), the sound's as a line, the music of a success or a
//   failure with none to follow it, the notice of a failure, and that objectives are missing.
//
// ge:summary Return to Castle Wolfenstein's way from level to level: the player's things, the fades
// ge:keywords rtcw campaign next-level persistent carry fade screen-fade sound-fade
// ge:keywords rtcw_carry rtcw_carried_on rtcw_fade_text objectivesnotcomplete
// ge:skill shooter
// ge:test tests/rtcw_passage_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign.hpp"

namespace shooters_edge::server {

struct RtcwScene;

struct RtcwLuggage {
  using Counts = std::array<int32_t, ge::classic::kRtcwListEntries>;
  using Rounds = std::array<int32_t, ge::classic::kRtcwMaxWeapons>;
  std::string map;  // the level it is for; empty: nothing is carried
  int32_t weapon = 0;
  std::array<int32_t, 2> weapons{};
  Rounds ammo{}, clips{};
  Counts stats{}, kept{}, powerups{}, holdable{};
};

RtcwLuggage rtcw_carry(const ge::classic::RtcwPlayerState& ps, std::string_view map);
// Given to `ps` when it was meant for `map`; false when it was not.
bool rtcw_carried_on(const RtcwLuggage& c, std::string_view map, ge::classic::RtcwPlayerState& ps);

// A fade's numbered text: `out` to black, or back in.
std::string rtcw_fade_text(bool out, int32_t start, int32_t length);

// The level is being left on success, was failed, or cannot be left yet, told in `scene`.
void rtcw_tell_left(RtcwScene& scene, const RtcwFade& fade);
void rtcw_tell_failed(RtcwScene& scene, const RtcwFade& fade);
// The screen and the sound going out as `fade` says.
void rtcw_tell_fade(RtcwScene& scene, const RtcwFade& fade);
void rtcw_tell_unfinished(RtcwScene& scene);

}  // namespace shooters_edge::server
