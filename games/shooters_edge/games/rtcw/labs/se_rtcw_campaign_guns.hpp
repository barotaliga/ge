// The mounted guns a map has and what its scripts do with them: the orders that send a character
// to one, those that name none the map has, and the scripts that keep a character at its gun. Part
// of the `se-rtcw-campaign` lab.
//
// ge:summary The campaign lab's count of mounted guns and of the script orders to take them
// ge:keywords lab rtcw campaign mounted-gun misc_mg42 mount forced_mg42_unmount
// ge:skill shooter labs
// ge:test tests/rtcw_campaign_mount_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>

#include "gen3/oob.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

namespace shooters_edge::labs {

struct RtcwGunTally {
  int64_t guns = 0;
  int64_t orders = 0;   // that send a character to one
  int64_t nowhere = 0;  // of them, those that name no gun of the map
  int64_t answers = 0;  // scripts that hear a character is about to leave its gun
};

inline void rtcw_count_guns(const server::RtcwSpLevel& level, const server::RtcwScriptFile& casts,
                            RtcwGunTally& tally) {
  using Entity = server::RtcwSpEntity;
  const auto names_a_gun = [&](const server::RtcwScriptAction& a) {
    return std::any_of(level.entities.begin(), level.entities.end(), [&](const Entity& e) {
      return e.spawn == server::kRtcwSpawnMiscMg42 && ge::gen3::same_word(e.target_name, a.text);
    });
  };
  for (const Entity& e : level.entities) {
    tally.guns += e.spawn == server::kRtcwSpawnMiscMg42;
    if (e.ai_name.empty()) continue;
    const server::RtcwScriptRead read = casts.read(e.ai_name);
    for (const server::RtcwScriptEvent& event : read.block.events) {
      tally.answers +=
          event.kind == static_cast<uint8_t>(server::RtcwCastEvent::kForcedMg42Unmount);
      for (const server::RtcwScriptAction& a : event.actions) {
        if (a.op != static_cast<uint8_t>(server::RtcwCastAction::kMount)) continue;
        ++tally.orders;
        tally.nowhere += !names_a_gun(a);
      }
    }
  }
}

}  // namespace shooters_edge::labs
