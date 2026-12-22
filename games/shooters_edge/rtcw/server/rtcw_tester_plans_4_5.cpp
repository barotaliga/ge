// The tester's plans for missions 4 and 5 (rtcw_tester_plans.hpp).
//
// ge:summary Return to Castle Wolfenstein's tester's plans for the levels of missions 4 and 5
// ge:keywords rtcw tester plans sfm factory trainyard swf norway xlabs boss2
// ge:skill shooter bots
// ge:test tests/rtcw_tester_test.cpp
#include <array>

#include "shooters_edge/rtcw/server/rtcw_tester_plans.hpp"

namespace shooters_edge::server {
namespace {

using Goal = RtcwTesterGoal;

constexpr std::array<RtcwTesterStep, 15> kSfm = {{
    {Goal::kTrigger, "action1", {}},
    {Goal::kTrigger, "action2", {}},
    {Goal::kTrigger, "action3", {}},
    {Goal::kTrigger, "action4", {}},
    {Goal::kTrigger, "action5", {}},
    {Goal::kTrigger, "action6", {}},
    {Goal::kTrigger, "action7", {}},
    {Goal::kTrigger, "gun_release", {}},
    {Goal::kTrigger, "action8", {}},
    {Goal::kTrigger, "action9", {}},
    {Goal::kTrigger, "action10", {}},
    {Goal::kTrigger, "action11", {}},
    {Goal::kTrigger, "action12", {}},
    {Goal::kTrigger, "action13", {}},
    {Goal::kTrigger, "realend", {}},
}};

constexpr std::array<RtcwTesterStep, 15> kFactory = {{
    {Goal::kTrigger, "action1", {}},
    {Goal::kTrigger, "action2", {}},
    {Goal::kTrigger, "action3", {}},
    {Goal::kTrigger, "action4", {}},
    {Goal::kTrigger, "action6_alt", {}},
    {Goal::kTrigger, "action8", {}},
    {Goal::kTrigger, "action9", {}},
    {Goal::kTrigger, "action10", {}},
    {Goal::kTrigger, "action10b", {}},
    {Goal::kTrigger, "action11a", {}},
    {Goal::kTrigger, "action12", {}},
    {Goal::kTrigger, "action13", {}},
    {Goal::kPlace, "the book", {852, -1044, 372}},
    {Goal::kUse, "t10", {620, 790, 300}},
    {Goal::kTrigger, "endmap", {}},
}};

constexpr std::array<RtcwTesterStep, 21> kTrainyard = {{
    {Goal::kTrigger, "action1", {}},  {Goal::kTrigger, "action2", {}},
    {Goal::kTrigger, "action3", {}},  {Goal::kTrigger, "action4", {}},
    {Goal::kTrigger, "action5", {}},  {Goal::kTrigger, "action10", {}},
    {Goal::kTrigger, "action11", {}}, {Goal::kTrigger, "action13", {}},
    {Goal::kTrigger, "action15", {}}, {Goal::kTrigger, "action16", {}},
    {Goal::kTrigger, "action17", {}}, {Goal::kUse, "t59", {}},
    {Goal::kUse, "t58", {}},          {Goal::kTrigger, "action18", {}},
    {Goal::kTrigger, "action19", {}}, {Goal::kTrigger, "action20", {}},
    {Goal::kTrigger, "action22", {}}, {Goal::kTrigger, "action23", {}},
    {Goal::kTrigger, "action24", {}}, {Goal::kUse, "t81", {}},
    {Goal::kTrigger, "endmap", {}},
}};

constexpr std::array<RtcwTesterStep, 22> kSwf = {{
    {Goal::kTrigger, "action1", {}},
    {Goal::kTrigger, "action2", {}},
    {Goal::kTrigger, "action3", {}},
    {Goal::kTrigger, "action4", {}},
    {Goal::kTrigger, "action6", {}},
    {Goal::kTrigger, "action7", {}},
    {Goal::kTrigger, "action8", {}},
    {Goal::kTrigger, "action9", {}},
    {Goal::kKill, "loper2", {}},
    {Goal::kKill, "loper3", {}},
    {Goal::kPlace, "past the turning door", {256, -930, 344}},
    {Goal::kTrigger, "action11", {}},
    {Goal::kUse, "t106", {}},
    {Goal::kTrigger, "action12", {}},
    {Goal::kTrigger, "action13", {}},
    {Goal::kTrigger, "action14", {}},
    {Goal::kTrigger, "action15", {}},
    {Goal::kTrigger, "action16", {}},
    {Goal::kTrigger, "action17", {}},
    {Goal::kTrigger, "action18", {}},
    {Goal::kTrigger, "endmap", {}},
    {Goal::kUse, "t177", {}},
}};

constexpr std::array<RtcwTesterStep, 10> kNorway = {{
    {Goal::kTrigger, "first_conversation", {}},
    {Goal::kTrigger, "truck_nazis", {}},
    {Goal::kTrigger, "balcony_before_mechanics", {}},
    {Goal::kTrigger, "sniper1", {}},
    {Goal::kTrigger, "mg42nest", {}},
    {Goal::kTrigger, "trigger_after_nest", {}},
    {Goal::kUse, "t375", {}},
    {Goal::kTrigger, "trigger_before_last_door", {}},
    {Goal::kUse, "buttontrigger", {}},
    {Goal::kTrigger, "endmap", {}},
}};

constexpr std::array<RtcwTesterStep, 14> kXlabs = {{
    {Goal::kTrigger, "action0a", {}},
    {Goal::kTrigger, "action1", {}},
    {Goal::kTrigger, "action2", {}},
    {Goal::kTrigger, "action3", {}},
    {Goal::kTrigger, "action4", {}},
    {Goal::kTrigger, "action5", {}},
    {Goal::kTrigger, "action6", {}},
    {Goal::kTrigger, "action7", {}},
    {Goal::kPlace, "the book", {1648, -1136, 24}},
    {Goal::kTrigger, "action11", {}},
    {Goal::kTrigger, "action12", {}},
    {Goal::kUse, "big_door1_open", {}},
    {Goal::kUse, "big_door2_open", {}},
    {Goal::kTrigger, "endmap", {}},
}};

constexpr std::array<RtcwTesterStep, 11> kBoss2 = {{
    {Goal::kUse, "big_door1_open", {}},
    {Goal::kTrigger, "action1", {}},
    {Goal::kTrigger, "action2a", {}},
    {Goal::kKill, "proto2", {}},
    {Goal::kTrigger, "action3", {}},
    {Goal::kKill, "super1", {}},
    {Goal::kTrigger, "action4", {}},
    {Goal::kUse, "t130", {}},
    {Goal::kRide, "the top", {1036, 1246, 590}},
    {Goal::kUse, "t492", {}},
    {Goal::kTrigger, "endmap", {}},
}};

}  // namespace

std::span<const RtcwTesterStep> rtcw_tester_plan_4_5(std::string_view map) {
  if (map == "sfm") return kSfm;
  if (map == "factory") return kFactory;
  if (map == "trainyard") return kTrainyard;
  if (map == "swf") return kSwf;
  if (map == "norway") return kNorway;
  if (map == "xlabs") return kXlabs;
  if (map == "boss2") return kBoss2;
  return {};
}

}  // namespace shooters_edge::server
