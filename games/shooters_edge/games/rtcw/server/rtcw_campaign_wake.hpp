// Characters by the names the map calls them: found, and put to sleep, out of the world, until a
// script's `alertentity` wakes them (rtcw_campaign_host.hpp).
//
// ge:summary Return to Castle Wolfenstein's characters found by name and put to sleep
// ge:keywords rtcw campaign sleeper inactive-character sleep target_kill cast-by-name
// ge:skill shooter
// ge:test tests/rtcw_game_switches_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooters_edge/games/rtcw/server/rtcw_campaign_frame.hpp"

namespace shooters_edge::server {

// Every character whose target name is `name` put to sleep: how many there were.
int32_t rtcw_campaign_sleep(RtcwGame& game, RtcwCampaign& campaign, std::string_view name);
// The slot of the character named `name` (`player`: the player's), -1 when none has joined.
int32_t rtcw_campaign_slot_named(const RtcwCampaign& campaign, std::string_view name);

}  // namespace shooters_edge::server
