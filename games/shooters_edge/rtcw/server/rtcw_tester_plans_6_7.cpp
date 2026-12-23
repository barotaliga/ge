// The tester's ways through missions 6 and 7: the dam, the village and the castle above it, then
// the dig and the end of the game (rtcw_tester_plans.hpp).
//
// ge:summary Return to Castle Wolfenstein's tester's plans for the levels of missions 6 and 7
// ge:keywords rtcw tester plan dam village2 chateau dark dig castle end boss
// ge:skill shooter bots
// ge:test tests/rtcw_tester_test.cpp
#include <array>
#include <utility>

#include "shooters_edge/rtcw/server/rtcw_tester_plans.hpp"

namespace shooters_edge::server {
namespace {

using Goal = RtcwTesterGoal;

constexpr std::array<RtcwTesterStep, 14> kDam = {{
    {Goal::kTrigger, "in_zone1", {}},
    {Goal::kTrigger, "in_tunnel", {}},
    {Goal::kBreak, "t641", {-1600, -2760, 1080}},
    {Goal::kBoard, "elevator1", {-2228, -2406, 1080}},
    {Goal::kUse, "t608", {-2200, -2400, 1080}},
    {Goal::kRide, "elevator1", {-2255, -1610, 2312}},
    {Goal::kTrigger, "in_zone3", {}},
    {Goal::kTrigger, "radio_room", {}},
    {Goal::kTrigger, "in_the_vents", {}},
    {Goal::kTrigger, "last_room2", {}},
    {Goal::kTrigger, "last_hallway", {}},
    {Goal::kTrigger, "last_4_guys", {}},
    {Goal::kUse, "t729", {-1650, 5280, 2360}},
    {Goal::kTrigger, "endmap", {}},
}};

// Six are to die, and nobody is to reach an alarm.
constexpr std::array<RtcwTesterStep, 19> kVillage2 = {{
    {Goal::kQuiet, "nobody is to reach an alarm", {}},
    {Goal::kTrigger, "action1", {}},
    {Goal::kKill, "officer1", {}},
    {Goal::kTrigger, "action2", {}},
    {Goal::kKill, "officer2", {}},
    {Goal::kTrigger, "action3", {}},
    {Goal::kKill, "officer3", {}},
    {Goal::kTrigger, "out_of_underground", {-332, -924, 8}},
    {Goal::kSnipe, "alarm_nazi13", {384, -744, 84}},
    {Goal::kSnipe, "alarm_nazi12", {384, -744, 84}},
    {Goal::kKill, "officer5", {}},
    {Goal::kBreak, "t296", {760, 480, 24}},
    {Goal::kTrigger, "last_two", {}},
    {Goal::kSnipe, "nazi15", {588, 636, 24}},
    {Goal::kKill, "nazi14", {}},
    {Goal::kKill, "nazi16", {}},
    {Goal::kKill, "04_help1", {}},
    {Goal::kKill, "officer4", {}},
    {Goal::kTrigger, "endmap", {}},
}};

// The château: up from the wine cellar, through the east wing and over the roof into the library,
// where the officer with the papers is, and down to the garden.
constexpr std::array<RtcwTesterStep, 10> kChateau = {{
    {Goal::kTrigger, "event1", {}},
    {Goal::kTrigger, "action1", {}},
    {Goal::kTrigger, "treasure_guards", {}},
    {Goal::kTrigger, "righthallway1", {}},
    {Goal::kTrigger, "action8_roof1", {440, 1672, 320}},
    {Goal::kTrigger, "action9_end_battle", {}},
    {Goal::kKill, "nazi18", {}},
    {Goal::kTrigger, "rocket", {}},
    {Goal::kTrigger, "last_hallway", {}},
    {Goal::kTrigger, "endmap", {}},
}};

// The ruins at night: over the hills to the circle, the two armoured soldiers there, then off the
// circle's middle until the last stroke has broken it open.
constexpr std::array<RtcwTesterStep, 9> kDark = {{
    {Goal::kTrigger, "encounter1", {}},
    {Goal::kTrigger, "encounter2", {}},
    {Goal::kTrigger, "encounter3", {}},
    {Goal::kTrigger, "encounter4", {}},
    {Goal::kTrigger, "zap", {}},
    {Goal::kKill, "ss1", {}},
    {Goal::kKill, "ss2", {}},
    // On the strip along its edge, which says he is out as long as he stands on it.
    {Goal::kPlace, "out from under the falling roof", {3232, 2781, 664}, 0, 17'000},
    {Goal::kTrigger, "endmap", {}},
}};

// The dig: through the caves to the hole in the last of them, down it into the water, up again by
// the ladders and round the hall to the two tablets.
constexpr std::array<RtcwTesterStep, 8> kDig = {{
    {Goal::kTrigger, "quake", {}},
    {Goal::kTrigger, "action1", {}},
    {Goal::kTrigger, "action13", {}},
    {Goal::kTrigger, "action14", {}},
    {Goal::kTrigger, "action10", {}},
    {Goal::kTrigger, "action12", {}},
    {Goal::kTrigger, "getobjective1", {}},
    {Goal::kTrigger, "endmap", {}},
}};

// The castle: out of the crypt through the boards, up through the old castle.
constexpr std::array<RtcwTesterStep, 22> kCastle = {{
    {Goal::kTrigger, "action1", {}},
    {Goal::kKill, "zombie1", {}},
    {Goal::kKill, "zombie2", {}},
    {Goal::kKill, "zombie3", {}},
    {Goal::kKill, "zombie5", {}},
    {Goal::kUse, "t553", {-128, -930, -330}},
    {Goal::kTrigger, "action4", {}},
    {Goal::kTrigger, "action5", {}},
    {Goal::kTrigger, "action6", {}},
    {Goal::kTrigger, "action7", {}},
    {Goal::kTrigger, "action8", {}},
    {Goal::kTrigger, "action12", {}},
    // Three men with rifles look at these doors from the corridor's far end: he opens them and
    // takes on who comes through from beside their line.
    {Goal::kUse, "t591", {}},
    {Goal::kInHaste, "out of their line", {}},
    {Goal::kPlace, "", {400, 0, 56}},
    {Goal::kLoud, "", {}},
    {Goal::kPlace, "", {400, 0, 56}, 0, 8000},
    {Goal::kTrigger, "action14", {}},
    {Goal::kTrigger, "action18", {}},
    {Goal::kUse, "t694", {1240, 2150, 24}},
    {Goal::kTrigger, "getobjective1", {}},
    {Goal::kTrigger, "endmap", {}},
}};

// The end: up to the dead king's circle and him brought down; the rest of the story plays itself.
constexpr std::array<RtcwTesterStep, 5> kEnd = {{
    {Goal::kTrigger, "action1", {}},
    {Goal::kInHaste, "in before he comes out: what falls shuts the way", {}},
    {Goal::kTrigger, "rubblefall1", {}},
    {Goal::kLoud, "", {}},
    {Goal::kKill, "heinrich", {300, -300, 60}},
}};

struct Level {
  std::string_view map;
  std::span<const RtcwTesterStep> steps;
};
constexpr std::array<Level, 7> kLevels = {{{"dam", kDam},
                                           {"village2", kVillage2},
                                           {"chateau", kChateau},
                                           {"dark", kDark},
                                           {"dig", kDig},
                                           {"castle", kCastle},
                                           {"end", kEnd}}};

}  // namespace

std::span<const RtcwTesterStep> rtcw_tester_plan_6_7(std::string_view map) {
  for (const Level& l : kLevels)
    if (l.map == map) return l.steps;
  return {};
}

}  // namespace shooters_edge::server
