// Tests: Return to Castle Wolfenstein's level scripts run
// (games/shooters_edge/games/rtcw/server/rtcw_script_run.hpp). Events answer by name, by health
// crossed, or always; an event that finishes at once hands the earlier run back, one that holds
// replaces it and counts up the id; a wait finishes only once more than its time has passed; the
// counters and their abort tests; resetscript holds one frame; backup and restore; the game's own
// actions go to the host; a held world runs no entity script; a cast's run keeps its pause, the
// player's loading rule and the first-call flag.
//
// ge:summary Tests of Return to Castle Wolfenstein's script run: events, waits, counters, backup
// ge:keywords rtcw script-run accum wait resetscript backupscript restorescript first-call
// ge:skill shooter testing
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_run.hpp"

namespace {

namespace sv = shooters_edge::server;
using sv::RtcwCastEvent;
using sv::RtcwEntityEvent;
using sv::RtcwScript;
using sv::RtcwScriptFile;
using sv::RtcwScriptKind;

// A host that records the game's actions; `trigger` finishes, `hold` never does.
struct Host {
  bool held_world = false;
  bool loading_game = false;
  std::vector<std::string> done;
  std::vector<std::string> faults;
  int carried = 0;
  int stopped = 0;
  ge::core::Rng random = ge::core::make_rng(7);

  bool held() const { return held_world; }
  bool loading() const { return loading_game; }
  bool act(RtcwScript&, const sv::RtcwScriptAction& a) {
    if (a.name == "gotomarker") return false;  // a move: never done here
    done.push_back(a.name + " " + a.text);
    return true;
  }
  void carry_on(RtcwScript&) { ++carried; }
  void stop_moving(RtcwScript&) { ++stopped; }
  ge::core::Rng& rng() { return random; }
  void fault(std::string f) { faults.push_back(std::move(f)); }
};

RtcwScript load(RtcwScriptKind kind, const char* text, const char* name) {
  const RtcwScriptFile f(kind, "maps/t", text);
  const auto r = f.read(name);
  CHECK(r.fault.empty());
  RtcwScript s;
  s.kind = kind;
  s.name = name;
  s.events = r.block.events;
  s.shape = r.block.kit;
  return s;
}

uint8_t ev(RtcwEntityEvent e) { return static_cast<uint8_t>(e); }

constexpr const char* kDoor = R"(door
{
	trigger open
	{
		alertentity door_a
		wait 500
		alertentity door_b
	}
	trigger quick
	{
		print fast
	}
	pain 50
	{
		print half
	}
	death
	{
		print gone
	}
}
)";

TEST(an_event_that_finishes_hands_back_the_earlier_run) {
  Host h;
  RtcwScript s = load(RtcwScriptKind::kEntity, kDoor, "door");
  sv::rtcw_script_event(s, ev(RtcwEntityEvent::kTrigger), "OPEN", 1000, h);
  CHECK(s.status.run.event == 0);
  CHECK(s.status.run.action == 1);
  CHECK(s.status.run.run_id == 1);
  CHECK(h.done.size() == 1);
  // A side trip that finishes leaves the waiting run as it was, id included.
  sv::rtcw_script_event(s, ev(RtcwEntityEvent::kTrigger), "quick", 1100, h);
  CHECK(s.status.run.event == 0 && s.status.run.action == 1 && s.status.run.run_id == 1);
  CHECK(h.done.back() == "print fast");
  // An unknown name starts nothing.
  sv::rtcw_script_event(s, ev(RtcwEntityEvent::kTrigger), "close", 1100, h);
  CHECK(s.status.run.run_id == 1);
  // The wait finishes only once more than 500 ms have passed since it began (1000).
  CHECK(!sv::rtcw_script_run(s, 1500, h));
  CHECK(sv::rtcw_script_run(s, 1550, h));
  CHECK(h.done.back() == "alertentity door_b");
  CHECK(s.status.run.event == -1);
}

TEST(pain_answers_when_its_health_is_crossed) {
  Host h;
  RtcwScript s = load(RtcwScriptKind::kEntity, kDoor, "door");
  sv::rtcw_script_event(s, ev(RtcwEntityEvent::kPain), "60 80", 0, h);
  CHECK(h.done.empty());
  sv::rtcw_script_event(s, ev(RtcwEntityEvent::kPain), "50 80", 0, h);
  CHECK(h.done.empty());
  sv::rtcw_script_event(s, ev(RtcwEntityEvent::kPain), "30 50", 0, h);
  CHECK(h.done.size() == 1 && h.done[0] == "print half");
  sv::rtcw_script_event(s, ev(RtcwEntityEvent::kDeath), "anything", 0, h);
  CHECK(h.done.back() == "print gone");
}

TEST(counters_and_their_tests) {
  Host h;
  const char* text = R"(c
{
	spawn
	{
		accum 1 set 5
		accum 1 inc 2
		accum 2 bitset 3
		accum 2 bitreset 3
		accum 2 bitset 1
		accum 3 random 4
	}
	trigger t
	{
		accum 1 abort_if_less_than 8
		print after
	}
	trigger u
	{
		accum 2 abort_if_not_bitset 1
		print bit
		accum 9 set 1
	}
}
)";
  RtcwScript s = load(RtcwScriptKind::kEntity, text, "c");
  sv::rtcw_script_event(s, ev(RtcwEntityEvent::kSpawn), "", 0, h);
  CHECK(s.counters[1] == 7);
  CHECK(s.counters[2] == 2);
  CHECK(s.counters[3] >= 0 && s.counters[3] < 4);
  sv::rtcw_script_event(s, ev(RtcwEntityEvent::kTrigger), "t", 0, h);
  CHECK(h.done.empty());
  s.counters[1] = 8;
  sv::rtcw_script_event(s, ev(RtcwEntityEvent::kTrigger), "t", 0, h);
  CHECK(h.done.size() == 1);
  sv::rtcw_script_event(s, ev(RtcwEntityEvent::kTrigger), "u", 0, h);
  CHECK(h.done.back() == "print bit");
  CHECK(h.faults.size() == 1);
  CHECK(h.faults[0].find("outside 0 to 7") != std::string::npos);
}

TEST(resetscript_holds_one_frame_then_the_event_goes_on) {
  Host h;
  RtcwScript s =
      load(RtcwScriptKind::kEntity, "r { trigger go { print a\nresetscript\nprint b\n} }", "r");
  sv::rtcw_script_event(s, ev(RtcwEntityEvent::kTrigger), "go", 100, h);
  CHECK(h.done.size() == 1 && s.status.run.action == 1);
  CHECK(!sv::rtcw_script_run(s, 100, h));
  CHECK(sv::rtcw_script_run(s, 150, h));
  CHECK(h.done.back() == "print b");
}

TEST(backup_keeps_the_frames_start_and_restore_returns_to_it) {
  Host h;
  const char* text = R"(m
{
	trigger go
	{
		gotomarker spot 100
	}
	trigger aside
	{
		backupscript
		print aside
		restorescript
	}
}
)";
  RtcwScript s = load(RtcwScriptKind::kEntity, text, "m");
  sv::rtcw_script_event(s, ev(RtcwEntityEvent::kTrigger), "go", 0, h);
  s.status.flags |= sv::kRtcwScriptMoving;
  sv::rtcw_script_frame_begins(s);
  sv::rtcw_script_event(s, ev(RtcwEntityEvent::kTrigger), "aside", 50, h);
  CHECK(h.stopped == 1);
  CHECK(h.done.back() == "print aside");
  // Restored to the move's event, its action started again now.
  CHECK(s.status.run.event == 0 && s.status.run.action == 0 && s.status.run.changed_ms == 50);
  CHECK((s.status.flags & sv::kRtcwScriptMoving) != 0);
}

TEST(a_held_world_runs_no_entity_script) {
  Host h;
  RtcwScript s = load(RtcwScriptKind::kEntity, kDoor, "door");
  h.held_world = true;
  sv::rtcw_script_event(s, ev(RtcwEntityEvent::kTrigger), "quick", 0, h);
  CHECK(h.done.empty());
  CHECK(s.status.run.event == 1);  // started, held until the world goes on
  h.held_world = false;
  CHECK(sv::rtcw_script_run(s, 50, h));
  CHECK(h.done.size() == 1);
}

TEST(a_casts_run_pauses_and_marks_first_calls) {
  Host h;
  const char* text = R"(player
{
	spawn
	{
		print spawned
	}
	trigger hold
	{
		gotomarker spot
	}
	enemysight
	{
		print seen
	}
}
)";
  RtcwScript s = load(RtcwScriptKind::kCast, text, "player");
  s.player = true;
  sv::rtcw_script_event(s, static_cast<uint8_t>(RtcwCastEvent::kTrigger), "hold", 0, h);
  CHECK(s.status.run.event == 1);
  CHECK((s.status.flags & sv::kRtcwScriptFirstCall) == 0);
  // A paused run reports nothing left and does not go on; forced, it does.
  s.pause_until = 100;
  CHECK(sv::rtcw_script_run(s, 50, h));
  CHECK(s.status.run.event == 1);
  // The player's run holds every event but spawn while a game loads.
  h.loading_game = true;
  CHECK(!sv::rtcw_script_run(s, 200, h));
  h.loading_game = false;
  // A named cast event with no name answers any name.
  sv::rtcw_script_event(s, static_cast<uint8_t>(RtcwCastEvent::kEnemySight), "nazi3", 300, h);
  CHECK(h.done.back() == "print seen");
  CHECK(s.status.run.event == 1);
}

TEST(a_trigger_that_changed_its_own_run_stops_there) {
  RtcwScript cast;
  cast.kind = RtcwScriptKind::kCast;
  cast.status.run.run_id = 4;
  CHECK(sv::rtcw_script_trigger_done(cast, 4, false, true));
  cast.status.run.run_id = 5;  // its run changed under the trigger, whoever it reached
  CHECK(!sv::rtcw_script_trigger_done(cast, 4, false, false));
  RtcwScript entity;
  entity.kind = RtcwScriptKind::kEntity;
  entity.status.run.run_id = 9;
  CHECK(!sv::rtcw_script_trigger_done(entity, 8, true, false));  // triggered itself
  CHECK(sv::rtcw_script_trigger_done(entity, 8, false, false));  // another entity
  CHECK(sv::rtcw_script_trigger_done(entity, 8, false, true));   // a cast member
  CHECK(sv::rtcw_script_trigger_done(entity, 9, true, false));   // itself, with no answering event
}

}  // namespace
