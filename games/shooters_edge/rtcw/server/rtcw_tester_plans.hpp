// THE TESTER'S PLANS (rtcw_tester.hpp): the way through each campaign level as steps, one file for
// each group of missions. A level its group does not name has an empty plan.
//
// ge:summary Return to Castle Wolfenstein's tester's plans: each campaign level's way as steps
// ge:keywords rtcw tester plans campaign levels missions steps playthrough
// ge:skill shooter bots
// ge:test tests/rtcw_tester_test.cpp
#pragma once

#include <span>
#include <string_view>

#include "shooters_edge/rtcw/server/rtcw_tester.hpp"

namespace shooters_edge::server {

std::span<const RtcwTesterStep> rtcw_tester_plan_1_3(std::string_view map);
std::span<const RtcwTesterStep> rtcw_tester_plan_4_5(std::string_view map);
std::span<const RtcwTesterStep> rtcw_tester_plan_6_7(std::string_view map);

}  // namespace shooters_edge::server
