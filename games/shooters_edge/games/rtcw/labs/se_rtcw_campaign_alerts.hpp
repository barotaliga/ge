// Who a map's scripts wake: the characters that wait asleep, those of them an `alertentity` names,
// and the orders that name nothing the map holds. Part of the `se-rtcw-campaign` lab.
//
// ge:summary The campaign lab's count of sleeping characters and the scripts that wake them
// ge:keywords lab rtcw campaign alertentity asleep wake trigger-spawn
// ge:skill shooter labs
// ge:test tests/rtcw_campaign_wake_test.cpp
#pragma once

#include <cstdint>
#include <set>
#include <string>

#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

namespace shooters_edge::labs {

struct RtcwAlertTally {
  int64_t asleep = 0;    // characters that wait for a script
  int64_t named = 0;     // of them, those a script wakes
  int64_t orders = 0;    // `alertentity` orders
  int64_t to_casts = 0;  // of them, those that name a character
  int64_t nothing = 0;   // and those that name nothing
};

// The map `level` counted into `tally`; `scripts` are its entity and its cast script.
inline void rtcw_count_alerts(const server::RtcwSpLevel& level,
                              const server::RtcwScriptFile& things,
                              const server::RtcwScriptFile& casts, RtcwAlertTally& tally) {
  using ge::gen3::same_text;
  const auto is_cast = [](const server::RtcwSpEntity& e) {
    return ge::classic::rtcw_cast_for_class(e.class_name) != ge::classic::RtcwCastCharacter::kNone;
  };
  std::set<int32_t> woken;
  const auto count = [&](const server::RtcwScriptFile& file, uint8_t op, bool by_own_name) {
    for (const std::string& block : file.names()) {
      const server::RtcwScriptRead read = file.read(block);
      if (!read.found) continue;
      for (const server::RtcwScriptEvent& ev : read.block.events) {
        for (const server::RtcwScriptAction& a : ev.actions) {
          if (a.op != op) continue;
          ++tally.orders;
          const server::RtcwSpEntity* named = nullptr;
          for (const server::RtcwSpEntity& e : level.entities)
            if (named == nullptr && same_text(e.target_name, a.text)) named = &e;
          for (const server::RtcwSpEntity& e : level.entities)
            if (named == nullptr && by_own_name && is_cast(e) && same_text(e.ai_name, a.text))
              named = &e;
          tally.nothing += named == nullptr;
          if (named == nullptr || !is_cast(*named)) continue;
          ++tally.to_casts;
          woken.insert(named->number);
        }
      }
    }
  };
  count(things, static_cast<uint8_t>(server::RtcwEntityAction::kAlertEntity), false);
  count(casts, static_cast<uint8_t>(server::RtcwCastAction::kAlertEntity), true);
  for (const server::RtcwSpEntity& e : level.entities) {
    if (!is_cast(e) || !server::rtcw_cast_setup(e, nullptr).inactive) continue;
    ++tally.asleep;
    tally.named += woken.contains(e.number);
  }
}

}  // namespace shooters_edge::labs
