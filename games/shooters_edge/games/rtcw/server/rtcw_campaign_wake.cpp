// The campaign's characters by name (rtcw_campaign_wake.hpp).
//
// ge:summary Return to Castle Wolfenstein's characters found by name and put to sleep
// ge:keywords rtcw campaign sleeper inactive-character sleep cast-by-name
// ge:skill shooter
// ge:test tests/rtcw_game_switches_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_wake.hpp"

#include "gen3/text.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

int32_t rtcw_campaign_sleep(RtcwGame& game, RtcwCampaign& campaign, std::string_view name) {
  int32_t found = 0;
  for (RtcwCampaignCast& cast : campaign.casts) {
    if (name.empty() || !g3::same_text(cast.target_name, name)) continue;
    ++found;
    cast.setup.inactive = true;
    if (cast.slot < 0) continue;
    campaign.waking[size_t(cast.slot)] = false;
    RtcwEnt& e = game.ents[size_t(cast.slot)];
    if (game.space != nullptr && e.r.linked) g3::space_unlink(*game.space, e);
  }
  return found;
}

int32_t rtcw_campaign_slot_named(const RtcwCampaign& campaign, std::string_view name) {
  if (name == "player") return 0;
  for (const RtcwCampaignCast& cast : campaign.casts)
    if (cast.slot >= 0 && cast.name == name) return cast.slot;
  return -1;
}

}  // namespace shooters_edge::server
