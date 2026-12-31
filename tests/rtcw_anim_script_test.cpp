// Tests: Return to Castle Wolfenstein's animation script (games/shooters_edge/games/rtcw/defs/
// rtcw_anim_script.hpp). Defines and the bits of a condition's values, value conditions and
// marks, commands with one part or two, durations and sounds, what a command marks on the table,
// the four kinds of list and how each is looked up, the shipped game's quirks (values that gather,
// a second word carried between conditions), the release's differences, and the faults. The
// game's 34 shipped scripts were checked against the game's own reader.
//
// ge:summary Tests of Return to Castle Wolfenstein's animation script (wolfanim.script)
// ge:keywords rtcw animation-script wolfanim-script define condition command movetype event
// ge:keywords statechange canned lookup
// ge:skill classic testing
// test-links: ge_classic
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_script.hpp"

using namespace ge::classic;

namespace {

constexpr RtcwRelease kSp = RtcwRelease::kSingle;
constexpr RtcwRelease kMp = RtcwRelease::kMulti;

RtcwAnimTable table() {
  RtcwAnimTable t;
  std::string why;
  CHECK_MSG(read_rtcw_anim_table("VERSION 2 SKELETAL STARTANIMS\n"
                                 "idle 0 10 10 20 0\n"
                                 "walk 10 10 10 20 -1\n"
                                 "run 20 10 10 20 -1\n"
                                 "shoot 30 5 0 20 0\n"
                                 "aim 35 5 0 20 0\n"
                                 "pain 40 5 0 20 0\n"
                                 "ENDANIMS\n",
                                 kSp, &t, &why),
            why);
  return t;
}

RtcwAnimScript read_ok(RtcwAnimTable& t, const std::string& text, RtcwRelease release = kSp) {
  RtcwAnimScript s;
  std::string why;
  CHECK_MSG(read_rtcw_anim_script(text, release, t, &s, &why), why);
  return s;
}

std::string read_fault(const std::string& text, RtcwRelease release = kSp) {
  RtcwAnimTable t = table();
  RtcwAnimScript s;
  std::string why;
  CHECK(!read_rtcw_anim_script(text, release, t, &s, &why));
  return why;
}

uint32_t bit(int n) { return 1u << n; }

}  // namespace

TEST(rtcw_anim_script_weapon_names_follow_each_release) {
  const auto sp = rtcw_anim_weapon_names(kSp);
  const auto mp = rtcw_anim_weapon_names(kMp);
  CHECK(sp.size() == 32);
  CHECK(mp.size() == 47);
  CHECK(sp[2] == "Luger" && mp[2] == "Luger");
  CHECK(sp[11] == "Colt" && mp[13] == "Colt");
  CHECK(sp[19] == "sp5 pistol");
  CHECK(mp[46] == "Binoculars");
  CHECK(sp[0] == "(unknown)");
}

TEST(rtcw_anim_script_reads_defines_and_conditions) {
  RtcwAnimTable t = table();
  const RtcwAnimScript s = read_ok(t,
                                   "DEFINES\n"
                                   "set weapons pistols = luger AND Colt\n"
                                   "set movetype moving = walk AND run\n"
                                   "ANIMATIONS\n"
                                   "STATE ALERT\n{\n"
                                   "  run\n  {\n"
                                   "    weapons pistols, movetype moving, mounted mg42, crouching\n"
                                   "    {\n      both run\n    }\n"
                                   "    weapons mauser rifle AND none, enemy_weapon pistols\n"
                                   "    {\n      both walk\n    }\n"
                                   "    default\n    {\n      both idle\n    }\n"
                                   "  }\n}\n");
  const RtcwAnimList& list = s.moves[kRtcwAlert][kRtcwMoveRun];
  CHECK(list.size() == 3);
  const RtcwAnimItem& first = s.items[size_t(list[0])];
  CHECK(first.conditions.size() == 4);
  CHECK(first.conditions[0].cond == kRtcwCondWeapons);
  CHECK(first.conditions[0].value[0] == (bit(2) | bit(11)));
  CHECK(first.conditions[1].cond == kRtcwCondMovetype);
  CHECK(first.conditions[1].value[0] == (bit(kRtcwMoveWalk) | bit(kRtcwMoveRun)));
  CHECK(first.conditions[2].cond == kRtcwCondMounted && first.conditions[2].value[0] == 1);
  CHECK(first.conditions[3].cond == kRtcwCondCrouching && first.conditions[3].value[0] == 1);
  const RtcwAnimItem& second = s.items[size_t(list[1])];
  CHECK(second.conditions[0].value[0] == (bit(4) | bit(0)));  // a two-word value, and none
  CHECK(second.conditions[1].cond == kRtcwCondEnemyWeapon);
  CHECK(second.conditions[1].value[0] == (bit(2) | bit(11)));  // weapon defines serve enemies
  CHECK(s.items[size_t(list[2])].conditions.empty());
}

TEST(rtcw_anim_script_reads_commands_and_marks_the_table) {
  RtcwAnimTable t = table();
  const RtcwAnimScript s =
      read_ok(t,
              "ANIMATIONS STATE RELAXED { walk { default {\n"
              "  legs walk torso aim duration 70 sound walkSound\n"
              "  torso shoot\n"
              "  both idle\n"
              "  sound onlySound\n"
              "} } }\n"
              "EVENTS\nfireweapon\n{\n  default\n  {\n    torso shoot\n  }\n}\n");
  const RtcwAnimItem& item = s.items[size_t(s.moves[kRtcwRelaxed][kRtcwMoveWalk][0])];
  CHECK(item.commands.size() == 4);
  const RtcwAnimCommand& two = item.commands[0];
  CHECK(two.part[0] == kRtcwPartLegs && two.clip[0] == 1);
  CHECK(two.part[1] == kRtcwPartTorso && two.clip[1] == 4);
  CHECK(two.duration[0] == t.clips[1].duration_ms);
  CHECK(two.duration[1] == 70);
  CHECK(two.sound == "walkSound");
  CHECK(item.commands[1].part[0] == kRtcwPartTorso && item.commands[1].part[1] == 0);
  CHECK(item.commands[2].part[0] == kRtcwPartBoth && item.commands[2].clip[0] == 0);
  CHECK(item.commands[3].part[0] == -1 && item.commands[3].sound == "onlySound");
  // The legs' and both's clips under a movetype take its bit; the torso's do not.
  CHECK(t.clips[1].movetypes == bit(kRtcwMoveWalk));
  CHECK(t.clips[0].movetypes == bit(kRtcwMoveWalk));
  CHECK(t.clips[4].movetypes == 0);
  // The fire event's clip becomes a firing clip.
  CHECK(t.clips[3].flags == kRtcwClipFiring);
  CHECK(t.clips[3].initial_ms == 40);
}

TEST(rtcw_anim_script_looks_items_up) {
  RtcwAnimTable t = table();
  const RtcwAnimScript s = read_ok(t,
                                   "ANIMATIONS\n"
                                   "STATE RELAXED { idle { default { both idle\n} } }\n"
                                   "STATE COMBAT { idle { weapons luger\n{ both aim\n} } }\n"
                                   "CANNED_ANIMATIONS\n"
                                   "STATE RELAXED { idle { default { both walk\n} } }\n"
                                   "STATECHANGES\n"
                                   "statechange relaxed alert { default { torso aim\n} }\n"
                                   "EVENTS\n"
                                   "pain { default { both pain\n} }\n"
                                   "death { default { } }\n");
  RtcwAnimNow now;
  const int relaxed = s.moves[kRtcwRelaxed][kRtcwMoveIdle][0];
  const int combat = s.moves[kRtcwCombat][kRtcwMoveIdle][0];
  CHECK(rtcw_move_item(s, kRtcwCombat, kRtcwMoveIdle, now) == relaxed);  // no luger: a lower state
  now.value[kRtcwCondWeapons][0] = bit(2);
  CHECK(rtcw_move_item(s, kRtcwCombat, kRtcwMoveIdle, now) == combat);
  CHECK(rtcw_move_item(s, kRtcwRelaxed, kRtcwMoveRun, now) == -1);
  CHECK(rtcw_canned_item(s, kRtcwRelaxed, kRtcwMoveIdle, now) >= 0);
  CHECK(rtcw_canned_item(s, kRtcwAlert, kRtcwMoveIdle, now) ==
        -1);  // canned clips do not fall back
  CHECK(rtcw_state_change_item(s, kRtcwRelaxed, kRtcwAlert, now) >= 0);
  CHECK(rtcw_state_change_item(s, kRtcwAlert, kRtcwRelaxed, now) == -1);
  CHECK(rtcw_event_item(s, kRtcwEventPain, now) >= 0);
  CHECK(rtcw_event_item(s, kRtcwEventDeath, now) == -1);  // an item with no commands is none
  RtcwAnimItem value_item;
  value_item.conditions.push_back({kRtcwCondHealthLevel, {2, 0}});
  CHECK(!rtcw_item_holds(value_item, now));
  now.value[kRtcwCondHealthLevel][0] = 2;
  CHECK(rtcw_item_holds(value_item, now));
}

TEST(rtcw_anim_script_keeps_the_shipped_games_quirks) {
  RtcwAnimTable t = table();
  // Values gather: after luger AND colt, MINUS mp40 takes away luger, colt and mp40 alike.
  const RtcwAnimScript s = read_ok(t,
                                   "ANIMATIONS STATE RELAXED { idle {\n"
                                   "weapons luger AND colt MINUS mp40\n{ both idle\n}\n"
                                   "weapons all, health_level 3, movetype walk\n{ both idle\n}\n"
                                   "} }\n");
  const RtcwAnimList& list = s.moves[kRtcwRelaxed][kRtcwMoveIdle];
  CHECK(s.items[size_t(list[0])].conditions[0].value[0] == 0);
  // The second word of `all` is carried through the value and into the movetype's bits.
  const RtcwAnimItem& carried = s.items[size_t(list[1])];
  CHECK(carried.conditions[1].value[0] == 2);
  CHECK(carried.conditions[2].value[0] == bit(kRtcwMoveWalk));
  CHECK(carried.conditions[2].value[1] == ~0u);
  // A movetype named twice starts its list again.
  RtcwAnimTable t2 = table();
  const RtcwAnimScript again = read_ok(t2,
                                       "ANIMATIONS STATE RELAXED {\n"
                                       "idle { default { both idle\n} }\n"
                                       "idle { default { both walk\n} }\n}\n");
  CHECK(again.moves[kRtcwRelaxed][kRtcwMoveIdle].size() == 1);
  CHECK(again.items.size() == 2);
}

TEST(rtcw_anim_script_differs_by_release) {
  const std::string fallen = "ANIMATIONS STATE RELAXED { fallen { default { both idle\n} } }\n";
  CHECK(read_fault(fallen, kSp).find("'fallen' is no movetype") != std::string::npos);
  RtcwAnimTable t = table();
  CHECK(read_ok(t, fallen, kMp).moves[kRtcwRelaxed][kRtcwMoveFallen].size() == 1);
  const std::string part =
      "ANIMATIONS STATE RELAXED { idle { default { both idle showpart 3\n} } }\n";
  RtcwAnimTable t2 = table();
  read_ok(t2, part, kSp);
  CHECK(read_fault(part, kMp).find("'showpart' is no command option") != std::string::npos);
  const std::string defense = "EVENTS pain { defense\n{ both pain\n} }\n";
  RtcwAnimTable t3 = table();
  read_ok(t3, defense, kSp);
  CHECK(read_fault(defense, kMp).find("'defense' is no condition") != std::string::npos);
}

TEST(rtcw_anim_script_refuses_what_it_cannot_read) {
  CHECK(read_fault("ANIMATIONS STATE RELAXED { idle { default { both sprint\n} } }")
            .find("'sprint' is no clip") != std::string::npos);
  CHECK(read_fault("ANIMATIONS STATE RELAXED { idle { weapons spoon\n{ both idle\n} } }")
            .find("'spoon' is no value of weapons") != std::string::npos);
  CHECK(read_fault("ANIMATIONS STATE RELAXED { idle { default { both idle sound a.wav\n} } }")
            .find("wav file") != std::string::npos);
  CHECK(read_fault("ANIMATIONS STATE RELAXED { idle { \"default\" { both idle\n} } }")
            .find("quoted word") != std::string::npos);
  CHECK(read_fault("ANIMATIONS STATE RELAXED { idle { default { both idle\n} }")
            .find("ends inside braces") != std::string::npos);
  CHECK(read_fault("ANIMATIONS STATE RELAXED { EVENTS }").find("'EVENTS' is out of place") !=
        std::string::npos);
  CHECK(read_fault("ANIMATIONS walk").find("where state was due") != std::string::npos);
  CHECK(read_fault("EVENTS pain { weapons , { both pain } }").find("ends before its value") !=
        std::string::npos);
  std::string nine = "EVENTS pain { default {\n";
  for (int i = 0; i < 9; ++i) nine += "both pain\n";
  CHECK(read_fault(nine + "} }").find("more than 8 commands") != std::string::npos);
  std::string many = "EVENTS pain {\n";
  for (int i = 0; i <= rtcw_most_list_items(kSp); ++i) many += "default { both pain\n}\n";
  CHECK(read_fault(many + "}").find("more than 32 items") != std::string::npos);
  RtcwAnimTable t = table();
  read_ok(t, many + "}", kMp);
}
