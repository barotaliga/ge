// Whom a map lets the player order about, and the doorways its characters wait at: the characters
// that take orders, those whose script answers one, and the areas before doors with the places to
// wait they name. Part of the `se-rtcw-campaign` lab.
//
// ge:summary The campaign lab's count of characters that take orders and of doorways with places
// ge:keywords lab rtcw campaign follower order activate trigger_aidoor ai_marker doorway
// ge:skill shooter labs
// ge:test tests/rtcw_campaign_company_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>

#include "gen3/oob.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

namespace shooters_edge::labs {

struct RtcwCompanyTally {
  int64_t takes_orders = 0;  // characters on the allies' or nobody's side
  int64_t answers = 0;       // of them, those whose script hears an order
  int64_t doorways = 0;      // areas characters stand in before a door
  int64_t doorless = 0;      // of them, those that name no door
  int64_t with_places = 0;   // and those with somewhere to wait
  int64_t places = 0;
};

inline void rtcw_count_company(const server::RtcwSpLevel& level,
                               const server::RtcwScriptFile& casts, RtcwCompanyTally& tally) {
  using Entity = server::RtcwSpEntity;
  using ge::gen3::same_word;
  for (const Entity& e : level.entities) {
    if (e.spawn == server::kRtcwSpawnTriggerAidoor) {
      ++tally.doorways;
      tally.doorless +=
          e.target.empty() ||
          std::none_of(level.entities.begin(), level.entities.end(),
                       [&](const Entity& o) { return same_word(o.target_name, e.target); });
      const auto places =
          e.target_name.empty()
              ? 0
              : std::count_if(level.entities.begin(), level.entities.end(), [&](const Entity& o) {
                  return !o.target.empty() && same_word(o.target, e.target_name);
                });
      tally.with_places += places > 0;
      tally.places += places;
    }
    if (ge::classic::rtcw_cast_for_class(e.class_name) == ge::classic::RtcwCastCharacter::kNone)
      continue;
    const server::RtcwScriptRead read = casts.read(e.ai_name);
    using Team = ge::classic::RtcwCastTeam;
    const int32_t team = server::rtcw_cast_setup(e, read.found ? &read.block : nullptr).team;
    if (team != static_cast<int32_t>(Team::kAllies) && team != static_cast<int32_t>(Team::kNeutral))
      continue;
    ++tally.takes_orders;
    tally.answers += std::any_of(
        read.block.events.begin(), read.block.events.end(), [](const server::RtcwScriptEvent& ev) {
          return ev.kind == static_cast<uint8_t>(server::RtcwCastEvent::kActivate);
        });
  }
}

}  // namespace shooters_edge::labs
