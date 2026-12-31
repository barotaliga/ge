// A CHARACTER AT A MOUNTED GUN: sent there by its level's script, it takes hold of the gun, turns
// it on its enemies within the gun's arc and lets go when they are all outside it.
//
// - **Orders**: `mount <name>` has it walk straight to the gun, face it and use it, done once it
//   holds it (or the gun is a wreck); `unmount` has it face as the gun rests and use it again, done
//   once it has let go. A press of its use key goes to the game in `RtcwCampaign::presses`.
// - **At the gun** (`rtcw_campaign_mounted`): it fires at its enemy, letting the trigger go for 0.7
//   to 1.4 s every 3 s. An enemy it cannot hit, outside the arc across, or 5 degrees outside it up
//   or below 10 down, has it look for another: the first within reach of the gun that it can hit,
//   else one it could but for what stands between. With no such enemy seen in the last 2 s it
//   levels the gun and waits.
// - **Leaving**: when it knows of enemies and all are outside the gun's reach its script hears
//   `forced_mg42_unmount`; unless that is denied it turns the gun back and lets go.
//
// ge:summary Return to Castle Wolfenstein's characters at mounted guns: sent there, firing, leaving
// ge:keywords rtcw campaign mount unmount mounted-gun mg42 forced_mg42_unmount dismount gunner
// ge:skill shooter
// ge:test tests/rtcw_campaign_mount_test.cpp
#pragma once

#include <string>

#include "shooters_edge/games/rtcw/server/rtcw_campaign_orders.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"

namespace shooters_edge::server {

// A character's order carried out when it is one of the above (rtcw_campaign_order's answer).
bool rtcw_campaign_mount_order(const RtcwOrder& o, bool& done, std::string& fault);

// Its frame at the gun.
void rtcw_campaign_mounted(const RtcwThinker& t);

}  // namespace shooters_edge::server
