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

constexpr std::array<RtcwTesterStep, 16> kEscape1 = {{
    {Goal::kPlace, "the luger by the cell", {1740, 1478, -760}},
    {Goal::kTrigger, "action1", {}},
    {Goal::kTrigger, "action1b", {}},
    {Goal::kTrigger, "action3", {}},
    {Goal::kTrigger, "action4", {}},
    {Goal::kTrigger, "action17", {}},
    {Goal::kTrigger, "action5", {}},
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

constexpr std::array<RtcwTesterStep, 18> kEscape2 = {{
    {Goal::kTrigger, "action1", {}},
    {Goal::kTrigger, "action2", {}},
    {Goal::kTrigger, "action3", {}},
    {Goal::kTrigger, "action4", {}},
    {Goal::kTrigger, "action5", {}},
    {Goal::kTrigger, "action6", {}},
    {Goal::kTrigger, "advance1", {}},
    {Goal::kTrigger, "action8", {}},
    {Goal::kTrigger, "action9", {}},
    {Goal::kTrigger, "action10", {}},
    {Goal::kTrigger, "action11", {}},
    {Goal::kTrigger, "action12", {}},
    {Goal::kTrigger, "action13", {}},
    {Goal::kTrigger, "action14", {}},
    {Goal::kUse, "t28", {}},  // whose guard opens the bridge
    {Goal::kTrigger, "action17", {}},
    {Goal::kUse, "t236", {}},  // the operator's door
    {Goal::kTrigger, "endmap", {}},
}};

constexpr std::array<RtcwTesterStep, 20> kTram = {{
    {Goal::kTrigger, "action1", {}},
    {Goal::kTrigger, "upstairs", {}},
    {Goal::kTrigger, "lookout", {}},
    {Goal::kTrigger, "action2", {}},
    {Goal::kTrigger, "action3", {}},
    {Goal::kUse, "t3", {}},  // power to the cable cars
    {Goal::kTrigger, "starttram", {}},
    {Goal::kPlace, "the car", {2640, -224, 920}},
    {Goal::kUse, "button1used", {2626, -180, 920}},
    {Goal::kRide, "the middle station", {-134, -224, 472}},
    {Goal::kUse, "t209", {}},  // the hatch down to the engine room
    {Goal::kUse, "t208", {}},  // power to the lower half
    {Goal::kPlace, "the car again", {-150, -200, 472}},
    {Goal::kUse, "button2used", {-150, -180, 472}},
    {Goal::kRide, "the lower station", {-2464, -224, -488}},
    {Goal::kTrigger, "action5", {}},
    {Goal::kTrigger, "action7", {}},
    {Goal::kTrigger, "action8", {}},
    {Goal::kTrigger, "action9", {}},
    {Goal::kTrigger, "endmap", {}},
}};

constexpr std::array<RtcwTesterStep, 10> kVillage1 = {{
    {Goal::kTrigger, "nearkess", {}},
    {Goal::kTrigger, "action3", {}},
    {Goal::kTrigger, "action6", {}},
    {Goal::kTrigger, "action8", {}},
    {Goal::kTrigger, "action9", {}},
    {Goal::kTrigger, "action10", {}},
    {Goal::kTrigger, "action11", {}},
    {Goal::kTrigger, "got_objective2", {}},
    {Goal::kPlace, "the shaft", {-384, 4476, -54}},
    {Goal::kDrop, "endmapb", {-384, 4544, -54}},
}};

constexpr std::array<RtcwTesterStep, 22> kCrypt1 = {{
    {Goal::kTrigger, "playergo", {}},
    {Goal::kTrigger, "action2", {}},
    {Goal::kTrigger, "action3", {}},
    {Goal::kTrigger, "action4a", {}},
    {Goal::kTrigger, "action4", {}},  // over what is left of the bridge
    {Goal::kUse, "t363", {}},         // shuts the way in, and bares the other lever
    {Goal::kUse, "t362", {}},         // the floor of the pit comes up
    {Goal::kTrigger, "action4c", {}},
    {Goal::kUse, "t364", {}},
    {Goal::kTrigger, "action6", {}},
    {Goal::kTrigger, "action6getup", {}},
    {Goal::kPlace, "the bridge that gives way", {-128, -60, 24}},
    {Goal::kTrigger, "action6a", {}},
    {Goal::kTrigger, "action7", {}},
    {Goal::kPlace, "the book", {716, -1520, -113}},  // no way out without it
    {Goal::kTrigger, "action8", {}},
    {Goal::kTrigger, "action8a", {}},
    {Goal::kTrigger, "action9", {}},
    {Goal::kTrigger, "lastscene", {}},
    {Goal::kPlace, "the passage that shuts on him", {-928, -400, 120}},
    {Goal::kUse, "t366", {-800, -576, 120}},
    {Goal::kTrigger, "endmap", {}},
}};

constexpr std::array<RtcwTesterStep, 15> kCrypt2 = {{
    {Goal::kTrigger, "action1", {}},
    {Goal::kUse, "t627", {}},  // the gate to the lower crypt
    {Goal::kTrigger, "action3", {}},
    // Three hidden switches let the block in the middle down: past the saws, over the pit, past the
    // blade.
    {Goal::kUse, "t629", {}},
    {Goal::kUse, "t141", {}},
    {Goal::kUse, "t628", {}},
    {Goal::kPlace, "the block", {-1472, -1600, -24}},
    {Goal::kRide, "the upper crypt", {-1472, -1600, 256}},
    {Goal::kTrigger, "action4", {}},
    {Goal::kUse, "t140", {}},  // the gate to the last hall
    {Goal::kPlace, "past the gate", {-1472, -2150, 264}},
    {Goal::kPlace, "the treasure", {-1472, -3472, 304}},
    {Goal::kPlace, "away from it", {-1472, -3250, 254}},  // fire comes up round it
    {Goal::kHunt, "the two that guard it", {}, 1},
    {Goal::kTrigger, "endmap", {}},
}};

constexpr std::array<RtcwTesterStep, 11> kChurch = {{
    {Goal::kTrigger, "action1", {}},
    {Goal::kUse, "t877", {}},  // the grate before the south hall
    {Goal::kTrigger, "action3", {}},
    {Goal::kTrigger, "action5", {}},
    {Goal::kTrigger, "action7", {}},
    {Goal::kTrigger, "action8", {}},
    {Goal::kUse, "t856", {}},  // the grate to the upper hall
    {Goal::kPlace, "the upper hall", {1700, 288, 632}},
    {Goal::kHunt, "twenty of the guard", {}, 3},
    {Goal::kBreak, "t855", {1672, 280, 648}},  // the bar across the last door
    {Goal::kTrigger, "endmap", {}},
}};

constexpr std::array<RtcwTesterStep, 6> kBoss1 = {{
    {Goal::kTrigger, "action1", {}},  // from here on the last scene is not his to cut
    {Goal::kTrigger, "enterbattle", {}},
    {Goal::kTrigger, "phitcorner1", {}},
    {Goal::kTrigger, "phitcorner2", {}},
    {Goal::kTrigger, "got_objective2", {}},
    {Goal::kTrigger, "endmap", {}},
}};

}  // namespace

std::span<const RtcwTesterStep> rtcw_tester_plan_1_3(std::string_view map) {
  if (map == "escape1") return kEscape1;
  if (map == "escape2") return kEscape2;
  if (map == "tram") return kTram;
  if (map == "village1") return kVillage1;
  if (map == "crypt1") return kCrypt1;
  if (map == "crypt2") return kCrypt2;
  if (map == "church") return kChurch;
  if (map == "boss1") return kBoss1;
  return {};
}

}  // namespace shooters_edge::server
