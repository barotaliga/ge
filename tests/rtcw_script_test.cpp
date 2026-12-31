// Tests: Return to Castle Wolfenstein's level scripts read
// (games/shooters_edge/games/rtcw/server/rtcw_script.hpp). A block is found by name without regard
// to case and read into events and actions; an action's words are the rest of its line, a quoted
// word put back in quotes; parameters are cut at the file's length; blocks before the entity's are
// only skipped, so their faults never show to it; a cast's attributes, states, corpse sharing and
// secrets; every fault names the file and line.
//
// ge:summary Tests of Return to Castle Wolfenstein's level script reader:
// ge:summary blocks, events, actions, faults
// ge:keywords rtcw script level-script ai-script attributes statechange fault
// ge:skill shooter testing
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script.hpp"

namespace {

using shooters_edge::server::RtcwCastAction;
using shooters_edge::server::RtcwCastAttribute;
using shooters_edge::server::RtcwCastEvent;
using shooters_edge::server::RtcwEntityAction;
using shooters_edge::server::RtcwEntityEvent;
using shooters_edge::server::RtcwScriptFile;
using shooters_edge::server::RtcwScriptKind;

constexpr const char* kEntityText = R"(//
// a scripted level
//
dialog // a counter
{
	spawn
	{
		accum 0 bitset 0
	}
	trigger timeing
	{
		accum 0 abort_if_not_bitset 0
		wait 1200
		trigger nazi1 door1 /* a note */
		playsound "sound/scenes/a b.wav" looping
	}
	pain 50
	{
		print hurt
	}
}

truck
{
	death
	{
		alertentity truck_boom
	}
}
)";

TEST(entity_block) {
  const RtcwScriptFile f(RtcwScriptKind::kEntity, "maps/test.script", kEntityText);
  const auto r = f.read("DIALOG");
  CHECK(r.found);
  CHECK(r.fault.empty());
  CHECK(r.block.name == std::string("dialog"));
  CHECK(r.block.events.size() == size_t{3});
  const auto& trig = r.block.events[1];
  CHECK(trig.kind == static_cast<uint8_t>(RtcwEntityEvent::kTrigger));
  CHECK(trig.params == std::string("timeing"));
  CHECK(trig.actions.size() == size_t{4});
  CHECK(trig.actions[1].op == static_cast<uint8_t>(RtcwEntityAction::kWait));
  CHECK(trig.actions[1].words.size() == size_t{1});
  CHECK(trig.actions[1].words[0] == std::string("1200"));
  CHECK(trig.actions[2].text == std::string("nazi1 door1"));
  CHECK(trig.actions[3].text == std::string("\"sound/scenes/a b.wav\" looping"));
  CHECK(trig.actions[3].words.size() == size_t{2});
  CHECK(trig.actions[3].words[0] == std::string("sound/scenes/a b.wav"));
  CHECK(r.block.events[2].kind == static_cast<uint8_t>(RtcwEntityEvent::kPain));
  CHECK(r.block.events[2].params == std::string("50"));
  const auto none = f.read("nobody");
  CHECK(!none.found);
  CHECK(none.fault.empty());
  const auto names = f.names();
  CHECK(names.size() == size_t{2});
  CHECK(f.faults().empty());
}

// A broken block refuses the whole file, whichever entity reads it, with the line it is on.
TEST(faults_where_they_show) {
  const char* text = R"(first
{
	spawn
	{
		nosuchaction 1
	}
}
second
{
	spawn
	{
		wait 10
	}
}
)";
  const RtcwScriptFile f(RtcwScriptKind::kEntity, "maps/broken.script", text);
  const auto second_read = f.read("second");
  CHECK(second_read.found);
  CHECK(second_read.fault.find("unknown action: nosuchaction (line 5)") != std::string::npos);
  CHECK(second_read.fault.find("maps/broken.script: ") == 0);
  CHECK(f.read("first").fault == second_read.fault);
  CHECK(f.faults().size() == size_t{1});
  const RtcwScriptFile events(RtcwScriptKind::kEntity, "maps/events.script",
                              "a { spawn { wait 1\n} flyaway { } }");
  CHECK(events.read("a").fault.find("unknown event: flyaway") != std::string::npos);
  // A frame fault shows to every entity that walks past it.
  const RtcwScriptFile frame(RtcwScriptKind::kEntity, "maps/frame.script",
                             "}\nlate { spawn { wait 1 } }");
  CHECK(frame.read("late").fault.find("'}' where a block's name was due") != std::string::npos);
  const RtcwScriptFile open(RtcwScriptKind::kEntity, "maps/open.script", "a { spawn { wait 1 }");
  CHECK(open.read("a").fault.find("ends inside") != std::string::npos);
}

TEST(cast_block) {
  const char* text = R"(player
{
	spawn
	{
		objectivesneeded 2
		abort_if_loadgame
		mu_start sound/music/l_briefing_1
	}
}
nazi1
{
	attributes
	{
		aim_skill 0.25
		bogus 7
		STARTING_HEALTH 40
	}
	statechange relaxed alert
	{
		runtomarker spot1
		foundsecret
	}
	friendlysightcorpse
	{
		objectivemet 1
	}
}
)";
  const RtcwScriptFile f(RtcwScriptKind::kCast, "maps/test.ai", text);
  const auto r = f.read("Nazi1");
  CHECK(r.fault.empty());
  CHECK(r.block.attribute_set[static_cast<size_t>(RtcwCastAttribute::kAimSkill)]);
  CHECK(r.block.attribute[static_cast<size_t>(RtcwCastAttribute::kAimSkill)] == 0.25f);
  CHECK(r.block.attribute[static_cast<size_t>(RtcwCastAttribute::kStartingHealth)] == 40.0f);
  CHECK(!r.block.attribute_set[static_cast<size_t>(RtcwCastAttribute::kFov)]);
  CHECK(r.block.events.size() == size_t{2});
  CHECK(r.block.events[0].kind == static_cast<uint8_t>(RtcwCastEvent::kStateChange));
  CHECK(r.block.events[0].params == std::string("relaxed alert"));
  CHECK(r.block.events[0].actions[0].op == static_cast<uint8_t>(RtcwCastAction::kGotoMarker));
  CHECK(r.block.events[0].actions[0].name == std::string("runtomarker"));
  CHECK(r.block.events[1].actions[0].op == static_cast<uint8_t>(RtcwCastAction::kObjectiveMet));
  CHECK(r.block.corpse_sharing_off);
  CHECK(r.block.secrets == 1);
  const RtcwScriptFile bad(RtcwScriptKind::kCast, "maps/bad.ai",
                           "x { statechange sleepy { wait 1\n} }");
  CHECK(bad.read("x").fault.find("unknown state 'sleepy'") != std::string::npos);
  // An entity file knows no cast action.
  const RtcwScriptFile wrong(RtcwScriptKind::kEntity, "maps/wrong.script",
                             "x { spawn { giveweapon a } }");
  CHECK(wrong.read("x").fault.find("unknown action: giveweapon") != std::string::npos);
}

// A cast script keeps 63 bytes of an action's text; an entity script 1023.
TEST(text_cut) {
  std::string longword(80, 'w');
  const std::string text = "x { spawn { print " + longword + " tail\n} }";
  const RtcwScriptFile cast(RtcwScriptKind::kCast, "maps/a.ai", text);
  const auto c = cast.read("x");
  CHECK(c.fault.empty());
  CHECK(c.block.events[0].actions[0].text.size() == size_t{63});
  CHECK(c.block.events[0].actions[0].words.size() == size_t{1});
  const RtcwScriptFile ent(RtcwScriptKind::kEntity, "maps/a.script", text);
  const auto e = ent.read("x");
  CHECK(e.block.events[0].actions[0].text == longword + " tail");
}

TEST(limits) {
  std::string many = "x { spawn {";
  for (int i = 0; i < 64; ++i) many += "\nwait 1";
  many += "\n} }";
  const RtcwScriptFile f(RtcwScriptKind::kEntity, "maps/m.script", many);
  CHECK(f.read("x").fault.find("more than 63") != std::string::npos);
  std::string events = "x {";
  for (int i = 0; i < 65; ++i) events += " spawn { }";
  events += " }";
  const RtcwScriptFile g(RtcwScriptKind::kEntity, "maps/e.script", events);
  CHECK(g.read("x").fault.find("more than 64") != std::string::npos);
}

TEST(tables) {
  using shooters_edge::server::rtcw_script_action_of;
  using shooters_edge::server::rtcw_script_event_of;
  CHECK(rtcw_script_event_of(RtcwScriptKind::kCast, "forced_mg42_unmount") ==
        static_cast<int>(RtcwCastEvent::kForcedMg42Unmount));
  CHECK(rtcw_script_action_of(RtcwScriptKind::kCast, "DENYACTIVATE") ==
        static_cast<int>(RtcwCastAction::kDeny));
  CHECK(rtcw_script_action_of(RtcwScriptKind::kEntity, "mu_queue") ==
        static_cast<int>(RtcwEntityAction::kMusicQueue));
  CHECK(rtcw_script_action_of(RtcwScriptKind::kEntity, "foundsecret") == -1);
}

}  // namespace
