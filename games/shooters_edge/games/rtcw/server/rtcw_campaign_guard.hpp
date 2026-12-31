// THE WARRIOR ZOMBIE'S SHIELD, and who charges.
//
// - **On guard** (`rtcw_campaign_guard_start`): with its armed enemy 128 units off or more and
//   looking at it, and no other warrior having taken guard within three seconds, it crouches behind
//   its shield for up to three seconds: nothing harms it and rounds glance off
//   (`RtcwGuard::kWhole`). After a second and a half it comes out early when its enemy is out of
//   sight, unarmed or looks elsewhere; with no enemy, or something to run from, at once. Then it
//   charges until its next swing.
// - **As it goes** (`rtcw_campaign_carries_on`, after each think): 200 to 600 units from an enemy
//   it saw within five seconds and stands in front of, it goes crouched, and two rounds in three
//   glance off (`RtcwGuard::kMost`).
// - **Charging** is a condition of the figure's animation script (it runs): the warrior's from its
//   guard, a flaming zombie's always, Helga's a while after each of her attacks.
//
// The game asks `RtcwCampaign::guards` of the body a round meets.
//
// ge:summary Return to Castle Wolfenstein's warrior zombie on guard, and which monsters charge
// ge:keywords rtcw cast warrior-zombie guard shield defense reflect charge charging helga
// ge:keywords flaming-zombie own-move
// ge:skill shooter
// ge:test tests/rtcw_campaign_blows_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"

namespace shooters_edge::server {

bool rtcw_campaign_guard_start(const RtcwThinker& t);
void rtcw_campaign_guard(const RtcwThinker& t);
// After its think and its script: what its kind does whatever else it does.
void rtcw_campaign_carries_on(const RtcwThinker& t);

}  // namespace shooters_edge::server
