// The tester's plans for missions 1 to 3 (rtcw_tester_plans.hpp).
//
// ge:summary Return to Castle Wolfenstein's tester's plans for the levels of missions 1 to 3
// ge:keywords rtcw tester plans escape1 escape2 tram village1 crypt1 crypt2 church boss1
// ge:skill shooter bots
// ge:test tests/rtcw_tester_test.cpp
#include <array>

#include "shooters_edge/rtcw/server/rtcw_tester_plans.hpp"

namespace shooters_edge::server {
namespace {

using Goal = RtcwTesterGoal;

constexpr std::array<RtcwTesterStep, 17> kEscape1 = {{
    {Goal::kPlace, "the luger by the cell", {1740, 1478, -760}},
    {Goal::kTrigger, "action1", {}},
    {Goal::kTrigger, "action1b", {}},
    {Goal::kTrigger, "action3", {}},
    {Goal::kTrigger, "action4", {}},
    {Goal::kTrigger, "action17", {}},
    {Goal::kTrigger, "action5", {}},
    {Goal::kTrigger, "action7", {}},
    {Goal::kTrigger, "action8", {}},
    {Goal::kTrigger, "action9", {}},
    {Goal::kTrigger, "action10b", {}},
    {Goal::kTrigger, "action11", {}},
    {Goal::kTrigger, "action18", {}},
    {Goal::kTrigger, "action13", {}},
    {Goal::kTrigger, "action21", {}},
    {Goal::kTrigger, "action14", {}},
    {Goal::kTrigger, "endmap", {}},
}};

}  // namespace

std::span<const RtcwTesterStep> rtcw_tester_plan_1_3(std::string_view map) {
  if (map == "escape1") return kEscape1;
  return {};
}

}  // namespace shooters_edge::server
