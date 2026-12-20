// LAB `gen3-script`: a level's event scripts read and run by the kit over a fixture text: two
// things (a lift and a door) own blocks; the lift's spawn waits and calls the door's trigger, the
// door answers with its own waits, a hit on the lift crosses a pain threshold, and an event
// fired mid-wait that ends at once gives the wait back. The world runs in 50 ms frames; every
// action performed is a row (its frame time, owner, event, action, argument), so a change in the
// runner's order or timing moves the digest.
//
// ge:summary Lab: the kit's level scripts over a fixture: every action with its time, in order
// ge:keywords lab gen3 level-script script-runner wait trigger pain-range done-not-yet fixture
// ge:skill gen3 labs
// ge:test tests/gen3_level_script_test.cpp
#include <array>
#include <string>
#include <string_view>

#include "gen3/level_script.hpp"
#include "lab/lab.hpp"

namespace {

namespace g3 = ge::gen3;

constexpr g3::ScriptEventKind kEvents[] = {{"spawn", g3::ScriptMatch::any},
                                           {"trigger", g3::ScriptMatch::text},
                                           {"pain", g3::ScriptMatch::range}};
constexpr std::string_view kActions[] = {"wait", "print", "trigger"};
const g3::ScriptWords kWords{.events = kEvents, .actions = kActions};

constexpr std::string_view kFixture = R"(
// The lift rises once the door has opened.
lift
{
  spawn
  {
    wait 200
    print "lift ready"
    trigger door open
    wait 300
    print "lift going up"
  }
  trigger bump
  {
    print bumped
  }
  pain 50
  {
    print "lift hurt badly"
  }
}
door
{
  trigger open
  {
    print opening
    wait 150
    print open
  }
}
)";

struct Thing {
  std::string_view name;
  g3::ScriptBlock block;
  g3::ScriptRunner runner;
};

// The level: its things, the clock, and what the scripts did.
struct World {
  std::array<Thing, 2> things{Thing{"lift", {}, {}}, Thing{"door", {}, {}}};
  ge::lab::LabTable rows{"actions", {"ms", "owner", "event", "action", "argument"}, {}};
  int32_t now = 0;
  int performed = 0, fired = 0;

  void fire(size_t who, int32_t event, std::string_view argument);
  void run_all();
};

// One thing's half of its script: waits by the clock, prints as rows, a trigger fires the named
// thing's trigger event.
struct Perform {
  World& w;
  size_t self;
  bool operator()(const g3::ScriptAction& a, const g3::ScriptRunner& r) const {
    const std::string_view what = kActions[static_cast<size_t>(a.action)];
    if (what == "wait") return g3::script_waited(r, std::stoi(a.argument), w.now);
    const Thing& me = w.things[self];
    const auto kind = me.block.events[static_cast<size_t>(r.event)].event;
    w.rows.rows.push_back({std::to_string(w.now), std::string(me.name),
                           std::string(kEvents[static_cast<size_t>(kind)].name), std::string(what),
                           a.argument});
    ++w.performed;
    if (what == "trigger") {
      const size_t space = a.argument.find(' ');
      const std::string name = a.argument.substr(0, space);
      const std::string arg = space == std::string::npos ? "" : a.argument.substr(space + 1);
      for (size_t i = 0; i < w.things.size(); ++i)
        if (w.things[i].name == name) w.fire(i, 1, arg);
    }
    return true;
  }
};

void World::fire(size_t who, int32_t event, std::string_view argument) {
  ++fired;
  Thing& t = things[who];
  g3::script_fire(t.runner, t.block, kWords, event, argument, now, Perform{*this, who});
}

void World::run_all() {
  for (size_t i = 0; i < things.size(); ++i)
    g3::script_run(things[i].runner, things[i].block, now, Perform{*this, i});
}

void run(ge::lab::Lab& lab) {
  World w;
  for (Thing& t : w.things) {
    std::string fault;
    if (!g3::read_script_block(kFixture, t.name, kWords, t.block, fault)) {
      lab.fail("the fixture script did not read for " + std::string(t.name) + ": " + fault,
               "next: fix kFixture in kits/gen3/labs/gen3_script_lab.cpp (skill: gen3).");
      return;
    }
  }
  w.fire(0, 0, "");  // the lift spawns
  for (int frame = 1; frame <= 40; ++frame) {
    w.now = frame * 50;
    if (w.now == 100) w.fire(0, 1, "bump");   // mid-wait: it ends at once, the wait carries on
    if (w.now == 900) w.fire(0, 2, "40 70");  // a hit from 70 to 40 crosses 50
    w.run_all();
  }
  lab.metric("actions-performed", w.performed, "actions");
  lab.metric("events-fired", w.fired, "events");
  lab.table(std::move(w.rows));
  lab.note("waits end strictly after their time: a 200 ms wait from 0 ends on the 250 ms frame");
}

const ge::lab::LabSpec kSpec{
    "gen3-script",
    ge::lab::LabKind::sim,
    "plugin:gen3",
    "kits/gen3/level_script",
    "gen3",
    "Does the kit read a level's scripts and run their events in order, waits and calls included?",
    {},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
