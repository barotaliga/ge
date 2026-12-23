// A level's event scripts (kits/gen3/level_script.hpp): the first block of the owner's name read
// (events, arguments, actions with the rest of their line), faults naming their line, a fired
// event matched (no argument, text, the pain range), the done/not-yet run, a wait, and an event
// that ends at once giving the earlier event back.
//
// ge:summary Tests: the kit's level scripts: blocks read, faults by line, matching, running
// ge:keywords test gen3 level-script read_script_block script_fire script_run script_waited
// ge:keywords pain-range run-id
// ge:skill gen3 testing
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/level_script.hpp"

namespace g3 = ge::gen3;

namespace {

const std::string kLook = "; read kits/gen3/level_script.cpp (skill: gen3)";

constexpr g3::ScriptEventKind kEvents[] = {{"spawn", g3::ScriptMatch::any},
                                           {"trigger", g3::ScriptMatch::text},
                                           {"pain", g3::ScriptMatch::range}};
constexpr std::string_view kActions[] = {"wait", "print", "trigger"};
const g3::ScriptWords kWords{.events = kEvents, .actions = kActions};

constexpr std::string_view kText = R"(
door1 { spawn {
  print "first"
} }
// the lift
lift1
{
  spawn
  {
    wait 500
    print "going up" now
  }
  trigger up
  {
    print up
  }
  trigger
  {
    print other
  }
  pain 50
  {
    print hurt
  }
}
lift1 { spawn {
  print never
} }
)";

}  // namespace

TEST(the_first_block_of_the_owners_name_is_read) {
  g3::ScriptBlock b;
  std::string fault;
  CHECK(g3::read_script_block(kText, "LIFT1", kWords, b, fault));
  CHECK_MSG(b.events.size() == 4, "lift1's four events, the second lift1 block unread" + kLook);
  CHECK(b.events[0].actions.size() == 2 && b.events[0].actions[0].argument == "500");
  CHECK_MSG(b.events[0].actions[1].argument == "\"going up\" now",
            "a word with spaces is quoted again, got " + b.events[0].actions[1].argument + kLook);
  CHECK(b.events[1].argument == "up" && b.events[2].argument.empty());
  CHECK(g3::read_script_block(kText, "nobody", kWords, b, fault) && b.events.empty());
}

TEST(a_fault_names_its_line) {
  g3::ScriptBlock b;
  std::string fault;
  CHECK(!g3::read_script_block("a {\n spawn {\n jump\n }\n}", "a", kWords, b, fault));
  CHECK_MSG(fault.find("unknown action") != std::string::npos &&
                fault.find("(line 3)") != std::string::npos,
            "got " + fault + kLook);
  CHECK(!g3::read_script_block("a { spawn { wait 1 ", "a", kWords, b, fault) &&
        fault.find("end of script found") != std::string::npos);
  CHECK(!g3::read_script_block("}", "a", kWords, b, fault) &&
        fault.find("not expected") != std::string::npos);
}

TEST(a_fired_event_matches_by_its_rule) {
  g3::ScriptBlock b;
  std::string fault;
  CHECK(g3::read_script_block(kText, "lift1", kWords, b, fault));
  const int32_t trigger = g3::script_event_index(kWords, "TRIGGER");
  CHECK(g3::script_find_event(b, kWords, trigger, "UP") == 1);
  CHECK_MSG(g3::script_find_event(b, kWords, trigger, "down") == 2,
            "an event written with no argument matches any" + kLook);
  const int32_t pain = g3::script_event_index(kWords, "pain");
  CHECK_MSG(g3::script_find_event(b, kWords, pain, "40 60") == 3,
            "a hit from 60 to 40 crosses 50" + kLook);
  CHECK(g3::script_find_event(b, kWords, pain, "50 60") == -1);
  CHECK(g3::script_find_event(b, kWords, pain, "10 40") == -1);
}

TEST(actions_run_until_one_is_not_done_and_a_quick_event_gives_the_place_back) {
  g3::ScriptBlock b;
  std::string fault;
  CHECK(g3::read_script_block(kText, "lift1", kWords, b, fault));
  std::vector<std::string> printed;
  int32_t now = 1000;
  const auto perform = [&](const g3::ScriptAction& a, const g3::ScriptRunner& r) {
    if (kActions[static_cast<size_t>(a.action)] == "wait")
      return g3::script_waited(r, std::stoi(a.argument), now);
    printed.push_back(a.argument);
    return true;
  };
  g3::ScriptRunner r;
  CHECK(g3::script_fire(r, b, kWords, 0, "", now, perform));
  CHECK_MSG(r.event == 0 && r.action == 0 && printed.empty(), "the wait holds the spawn" + kLook);
  // A trigger that ends at once: the spawn's place comes back.
  now = 1200;
  CHECK(g3::script_fire(r, b, kWords, 1, "up", now, perform));
  CHECK_MSG(r.event == 0 && printed.size() == 1 && printed[0] == "up",
            "a quick event gives the earlier one back" + kLook);
  now = 1500;  // 1000 + 500 is not before 1500
  g3::script_run(r, b, now, perform);
  CHECK(r.event == 0 && printed.size() == 1);
  now = 1501;
  g3::script_run(r, b, now, perform);
  CHECK_MSG(r.event == -1 && printed.size() == 2, "the wait ends strictly after its time" + kLook);
}

TEST(a_listener_is_told_each_step_once_as_it_starts) {
  g3::ScriptBlock b;
  std::string fault;
  CHECK(g3::read_script_block(kText, "lift1", kWords, b, fault));
  int32_t now = 1000;
  const auto perform = [&](const g3::ScriptAction& a, const g3::ScriptRunner& r) {
    return kActions[static_cast<size_t>(a.action)] != "wait" ||
           g3::script_waited(r, std::stoi(a.argument), now);
  };
  std::vector<std::string> told;
  const auto tell = [&](const g3::ScriptEvent& e, const g3::ScriptAction& a) {
    told.push_back(g3::script_step_text(kWords, {"lift1", e, a}));
  };
  g3::ScriptRunner r;
  CHECK(g3::script_fire(r, b, kWords, 0, "", now, perform, tell));
  for (now = 1100; now < 1500; now += 100) g3::script_run(r, b, now, perform, tell);
  CHECK_MSG(told.size() == 1 && told[0].starts_with("lift1: spawn: wait 500 (line "),
            "a wait asked five times is told once" + kLook);
  CHECK(g3::script_fire(r, b, kWords, 1, "up", now, perform, tell));  // ends at once
  CHECK(told.size() == 2 && told[1].starts_with("lift1: trigger up: print up (line "));
  now = 1600;
  g3::script_run(r, b, now, perform, tell);
  CHECK_MSG(told.size() == 3 && told[2].starts_with("lift1: spawn: print \"going up\" now (line "),
            "the wait not told again, the step after it told" + kLook);
}
