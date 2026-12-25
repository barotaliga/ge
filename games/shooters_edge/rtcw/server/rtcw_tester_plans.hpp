// THE CAMPAIGN'S LEVELS AS STEPS for the shared campaign player (kits/shooterbots/solo_plan.hpp has
// the words): the events their scripts wait for, in order, and what a level does not tell one who
// plays it. What each name stands for is in rtcw_tester_things.hpp.
//
// ge:summary Steps by which the shared player plays Return to Castle Wolfenstein's levels
// ge:keywords rtcw tester solo_plan steps levels escape1 crypt1 dam castle action exit
// ge:skill shooter bots shooterbots
// ge:test tests/rtcw_tester_test.cpp
#pragma once

#include <string_view>

namespace shooters_edge::server {

struct RtcwTesterLevel {
  std::string_view map, steps;
  // Where he is put as it begins, "x y z", when the way there is too narrow for his way search.
  std::string_view from = {};
  // Nobody sees or hears him and he fights nobody: one alarm loses the level, and he cannot sneak.
  bool unseen = false;
};

inline constexpr RtcwTesterLevel kRtcwTesterLevels[] = {
    {"escape1",
     "stand 1740 1478 -760\ntouch action1\ntouch action1b\ntouch action3\nstand -300 752 "
     "-340\ntouch action4\n"
     "touch action17\ntouch action5\ntouch action8\ntouch action9\ntouch action10b\n"
     "touch action11\ntouch action18\ntouch action13\ntouch action21\ntouch action14\n"
     "leave\n"},
    {"escape2",
     "touch action1\ntouch action2\ntouch action3\ntouch action4\ntouch action5\n"
     "touch action6\ntouch advance1\ntouch action8\ntouch action9\ntouch action10\n"
     "touch action11\ntouch action12\nclear opennextarea\ntouch action13\ntouch action14\n"
     "work t28 from 620 1664 -56\n"
     "touch action17\nwork t236\nleave\n"},
    {"tram",
     "touch action1\ntouch upstairs\ntouch lookout\ntouch action2\ntouch action3\n"
     "work t3\ntouch starttram\nstand 2640 -224 920\nrush\n"
     "work button1used from 2626 -180 920\nride tramcar to -134 -224 472\nloud\nwork t209\n"
     "work t208\nstand -150 -200 472\nrush\nwork button2used from -172 -190 472\n"
     "ride tramcar to -2464 -224 -488\nloud\ntouch action5\ntouch action7\ntouch action8\ntouch "
     "action9\nleave\n"},
    {"village1",
     "touch nearkess\ntouch action3\ntouch action6\ntouch action8\ntouch action9\n"
     "touch action10\ntouch action11\ntouch got_objective2\nstand -384 4476 -54\n"
     "leave endmapb\n"},
    {"crypt1",
     "touch playergo\ntouch action2\ntouch action3\ntouch action4a\ntouch action4\n"
     "work t363\nwork t362\ntouch action4c\nwork t364\ntouch action6\ntouch action6getup\n"
     "stand -128 -60 24\ntouch action6a\ntouch action7\nstand 716 -1520 -113\n"
     "touch action8\ntouch action8a\ntouch action9\ntouch lastscene\nstand -928 -400 120\n"
     "work t366 from -800 -576 120\nleave\n"},
    {"crypt2",
     "touch action1\nwork t627\ntouch action3\nwork t629\nwork t141\nwork t628\n"
     "stand -1472 -1600 -24\nride bigblock to -1472 -1600 256\ntouch action4\nwork t140\n"
     "stand -1472 -2150 264\nstand -1472 -3472 304\nstand -1472 -3250 254\n"
     "clear objective1\nleave\n"},
    {"church",
     "touch action1\nwork t877\ntouch action3\nslay elite8\ntouch action5\n"
     "touch action7\ntouch action8\nwork t856\nstand 600 700 608 stay 12\nstand 1700 288 "
     "632\nstand 560 -40 "
     "1112\nclear objective3\n"
     "work t855 from 1672 280 648\nleave\n"},
    {"boss1",
     "touch action1\ntouch enterbattle\ntouch phitcorner1\ntouch phitcorner2\n"
     "touch got_objective2\nleave\n"},
    {"forest",
     "touch action1\ntouch fighters\ntouch action2\ncalm\ntouch action3\ntouch action3b\n"
     "touch action4\nwork t132\ntouch action5\ntouch got_objective1\n"
     "touch weapon_snooperrifle\ntouch got_objective2\nleave\n",
     "", true},
    // He is set down past the crate behind the truck he starts in: a person squeezes by it.
    {"rocket",
     "work truckdoor_toggle\ntouch action1\ntouch action2b\ntouch action3\ntouch action5\n"
     "touch action4\nwork train_button\ntouch action7\nwork e2_toggle_dwnbtn\n"
     "stand -1640 1110 -360 stay 15\nwork t323\nride elevator2 to -1504 1088 330\n"
     "touch action9a\ntouch action10\nwork abort_launch\nwork v2_door1_open\ntouch action11\n"
     "touch action12\ntouch action13\ntouch action14\ntouch action16\ntouch action17\n"
     "touch action18\ntouch action18a\ntouch action18b\ntouch action20\ntouch action21\n"
     "leave\n",
     "2719 -800 69"},
    {"baseout",
     "touch action1\ntouch action2\ntouch action4\ntouch action4b\ntouch action5\n"
     "touch action6\nslay nazi20\nslay nazi14\ntouch action7\nslay nazi21\ntouch action8\ntouch "
     "action9a\n"
     "work t438 from 230 2336 360\ntouch got_objective2\nleave\n"},
    {"assault",
     "touch action1\ntouch action2\ntouch action2a\ntouch action3\ntouch action4\n"
     "work t163\nstand -1020 -80 504 stay 35\ntouch action4b\ntouch action5\nwork t194\nstand "
     "-3640 5142 632 stay 30\nwork t193\n"
     "work t198\nwork t196\ntouch action6\ntouch action7\nleave\n"},
    {"sfm",
     "touch action1\ntouch action2\ntouch action3\ntouch action4\nslay nazi1\nslay nazi2\n"
     "slay nazi3\nslay nazi4\nslay nazi5\nslay nazi21 from 1830 -1173 -104\nslay nazi6\n"
     "touch action5\nslay nazi7\nstand 800 -936 -104 stay 14\ntouch action6\ntouch action6b\n"
     "slay nazi11\nslay nazi12\nslay nazi8\nslay nazi10\nslay venom1\nstand 1219 1077 -104\n"
     "touch action6c\nrush\nslay dummy1\nslay nazi14\nslay nazi15\nslay dummy2\nclear t99\n"
     "touch action7\ntouch action8\nloud\ntouch action9\ntouch action10\n"
     "touch action11\ntouch action12\ntouch action13\nleave\n"},
    {"factory",
     "touch action1\ntouch action2\ntouch action3\ntouch action4\ntouch action6_alt\n"
     "touch action8\ntouch action9\ntouch action10\ntouch action10b\ntouch action11a\n"
     "touch action12\ntouch action13\nstand 852 -1044 372\nwork t10 from 620 790 300\n"
     "leave\n"},
    {"trainyard",
     "touch action1\ntouch action2\ntouch action3\ntouch action4\ntouch action5\n"
     "touch action10\ntouch action11\ntouch action13\ntouch action15\ntouch action16\n"
     "touch action17\nwork t59\nwork t58\ntouch action18\ntouch action19\ntouch action20\n"
     "touch action22\ntouch action23\ntouch action24\nwork t81\nleave\n"},
    {"swf",
     "touch action1\ntouch action2\ntouch action3\ntouch action4\ntouch action6\n"
     "touch action7\ntouch action8\ntouch action9\nslay loper2\nslay loper3\n"
     "stand 300 -930 344\ntouch action11\nwork t106\ntouch action12\ntouch action13\n"
     "touch action14\ntouch action15\ntouch action16\ntouch action17\ntouch action18\n"
     "touch endmap\nwork t177\nleave\n"},
    {"norway",
     "touch first_conversation\ntouch truck_nazis\ntouch balcony_before_mechanics\n"
     "touch sniper1\ntouch mg42nest\ntouch trigger_after_nest\nwork t375 from -4365 -2008 461\n"
     "stand -4357 -2008 494 stay 9\ntouch trigger_before_last_door\nwork buttontrigger\nleave\n"},
    {"xlabs",
     "touch action0a\ntouch action1\ntouch action2\ntouch action3\ntouch action4\n"
     "touch action5\ntouch action6\ntouch action7\nstand 1648 -1136 24\ntouch action11\n"
     "touch action12\nwork big_door1_open\nwork big_door2_open\nleave\n"},
    {"boss2",
     "work big_door1_open\ntouch action1\ntouch action2a\nslay proto2\nstand 28 -1935 -24\nstand "
     "-206 -1728 -40\ntouch action3\n"
     "rush\nstand 487 941 56\nstand 340 940 -104\nslay super1\nloud\ntouch action4\nwork "
     "t130\nride elevator1 to 1036 1246 568\nwork t492\n"
     "leave\n"},
    {"dam",
     "touch in_zone1\ntouch in_tunnel\nwork t641 from -1600 -2760 1080\n"
     "ride elevator1 to -2228 -2406 1080\nwork t608 from -2200 -2400 1080\n"
     "ride elevator1 to -2255 -1610 2312\ntouch in_zone3\ntouch radio_room\n"
     "touch in_the_vents\ntouch last_room2\ntouch last_hallway\ntouch last_4_guys\n"
     "work t729 from -1650 5280 2360\nstand -1420 5290 2328 stay 8\nleave\n"},
    {"village2",
     "calm\ntouch action1\nslay officer1\ntouch action2\nslay officer2\ntouch action3\n"
     "slay officer3\ntouch out_of_underground near -332 -924 8\n"
     "slay alarm_nazi13 from 384 -744 84\nslay alarm_nazi12 from 384 -744 84\n"
     "slay officer5\nwork t296 from 760 480 24\ntouch last_two\n"
     "slay nazi15 from 588 636 24\nslay nazi14\nslay nazi16\nslay 04_help1\n"
     "slay officer4\nleave\n"},
    {"chateau",
     "touch event1\ntouch action1\nslay nazi4\nslay nazi4a\ntouch action2\nslay nazi7\n"
     "slay nazi7a\nslay eg1\nslay eg2\ntouch treasure_guards\ntouch righthallway1\n"
     "touch action8_roof1 near 440 1672 320\ntouch action9_end_battle\nslay nazi18\n"
     "touch rocket\ntouch last_hallway\nleave\n"},
    {"dark",
     "touch encounter1\ntouch encounter2\ntouch encounter3\ntouch encounter4\ntouch zap\n"
     "slay ss1\nslay ss2\nstand 3232 2781 664 stay 17\nleave\n"},
    {"dig",
     "touch quake\ntouch action1\ntouch action13\ntouch action14\ntouch action10\n"
     "slay proto3\ntouch action12\ntouch getobjective1\nleave\n"},
    {"castle",
     "touch action1\nslay zombie1\nslay zombie2\nslay zombie3\nslay zombie5\n"
     "work *90 from -128 -930 -330\ntouch action4\ntouch action5\ntouch action6\n"
     "touch action7\ntouch action8\ntouch action12\nwork t592\nrush\nstand 160 300 24\n"
     "stand 160 300 24 stay 30\nloud\nslay nazi4\nslay nazi5\nslay elite2\ntouch action14\nslay "
     "elite3\nslay elite4\n"
     "touch action15\nslay nazi9\nslay nazi8\ntouch action16\nslay elite5\n"
     "slay nazi11\nslay nazi12\ntouch action17\nslay nazi13\ntouch action18\nslay nazi14\n"
     "slay nazi15\nwork t694 from 1240 2150 24\ntouch getobjective1\nleave\n"},
    {"end", "touch action1\nrush\ntouch rubblefall1\nloud\nslay heinrich\nleave\n"},
};

// The level `map`; one that is not here is left by its best way out.
constexpr RtcwTesterLevel rtcw_tester_level(std::string_view map) {
  for (const RtcwTesterLevel& l : kRtcwTesterLevels)
    if (l.map == map) return l;
  return {map, "leave"};
}

}  // namespace shooters_edge::server
