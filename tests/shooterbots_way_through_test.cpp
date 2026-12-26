// The way's traps while doors stay shut (bot/brain/way_through.hpp `way_shut_trap`): a
// closet a drop leads into, whose only way back to the main part is a door no touch opens, is a
// trap while that door is barred and none once it is not. On e1m4 the bot dropped into the ogres'
// closet over the slime pit to kill them and stood there for the last eight minutes: its door
// opens only from a trigger down in the pit. And a link from a node at a shut wall's rim:
// away from the wall it is open, through it shut (`way_link_in_box`).
//
// ge:summary Tests for the way: a closet behind a barred door is a trap; the chase clock runs on
// ge:keywords test way_through way_shut_trap shuttrap trap closet barred door drop core e1m4
// ge:keywords way_link_in_box rim boss1 way_prey_run prey chase-clock jail1
// ge:keywords way_prey_trapped hopeful
// ge:skill shooterbots testing
#include <cstdint>
#include <vector>

#include "bot/brain/way_through.hpp"
#include "check.hpp"

namespace {

namespace sb = ge::shooterbots;

constexpr int32_t kDoor = 130;

// Nodes 0 and 1 the core (walked both ways), 1 drops to 2 (the closet), and 2 walks back to 0
// through the door.
sb::NavGraph closet() {
  sb::NavGraph g;
  g.nodes.resize(3);
  const auto link = [](int32_t to, sb::NavKind kind, int32_t mover) {
    sb::NavLink l;
    l.to = to;
    l.kind = kind;
    l.mover = mover;
    return l;
  };
  g.links = {link(1, sb::NavKind::walk, -1), link(0, sb::NavKind::walk, -1),
             link(2, sb::NavKind::drop, -1), link(0, sb::NavKind::walk, kDoor)};
  g.nodes[0].first_link = 0;
  g.nodes[0].links = 1;
  g.nodes[1].first_link = 1;
  g.nodes[1].links = 2;
  g.nodes[2].first_link = 3;
  g.nodes[2].links = 1;
  return g;
}

}  // namespace

TEST(a_closet_whose_only_way_out_is_a_barred_door_is_a_trap) {
  const sb::NavGraph g = closet();
  const std::vector<uint8_t> core{1, 1, 0};
  const std::vector<uint8_t> shut = sb::way_shut_trap(g, core, {kDoor});
  CHECK(shut[2] == 1);
  CHECK(shut[0] == 0 && shut[1] == 0);
}

TEST(the_closet_is_no_trap_once_its_door_is_not_barred) {
  const sb::NavGraph g = closet();
  const std::vector<uint8_t> core{1, 1, 0};
  const std::vector<uint8_t> open = sb::way_shut_trap(g, core, {});
  CHECK(open[0] == 0 && open[1] == 0 && open[2] == 0);
  // Another door barred: still a way back through this one.
  const std::vector<uint8_t> other = sb::way_shut_trap(g, core, {kDoor + 1});
  CHECK(other[2] == 0);
}

// The prey in the closet while every door is hoped open (`hopeful_until`: the plan bars none):
// the traps from the doors shut with no hope taken still hold it, so he is never sent down to it
// (e1m4's ogres in the pit, chased in at 441 s, stood him there for the rest of the map).
TEST(prey_in_a_closet_whose_door_is_shut_waits_while_every_door_is_hoped_open) {
  const sb::NavGraph g = closet();
  const std::vector<uint8_t> core{1, 1, 0};
  const std::vector<uint8_t> pools(3, 0);
  const std::vector<uint8_t> hoped = sb::way_shut_trap(g, core, {});
  CHECK(!sb::way_prey_trapped(pools, hoped, 2, 1));  // the plan's own traps: none
  const std::vector<uint8_t> held = sb::way_shut_trap(g, core, {kDoor});
  CHECK_MSG(sb::way_prey_trapped(pools, held, 2, 1),
            "prey in a closet behind a door still shut was chased from the core while the doors "
            "were hoped open: the held traps (WayThrough::held_trap) must hold it "
            "(way_prey_trapped in way_gates.cpp)");
  CHECK(!sb::way_prey_trapped(pools, held, 2, 2));  // in it himself: fought there
  CHECK(!sb::way_prey_trapped(pools, held, 0, 1));  // in the core: chased
  // A pool he cannot climb out of holds it too.
  CHECK(sb::way_prey_trapped({0, 0, 1}, {}, 2, 0));
}

// A shut wall's box (boss1's before the lift: x -1188..-1176, grown by the player's box): a node 4
// units into it on the near side, the way through it shut, the way away from it open.
TEST(a_link_away_from_a_shut_walls_rim_is_open_and_one_through_it_is_not) {
  const ge::shooter::Vec3f lo{-1188 - 15, -130 - 15, 1120 - 31}, hi{-1176 + 15, 2 + 15, 1220 + 23};
  const ge::shooter::Vec3f rim{-1200, -112, 1144};
  CHECK_MSG(!sb::way_link_in_box(rim, {-1232, -112, 1144}, lo, hi, true),
            "a link from a node at a shut wall's rim away from the wall was shut: its start is "
            "not the wall's (way_link_in_box in way_hands.cpp)");
  CHECK_MSG(sb::way_link_in_box(rim, {-1168, -112, 1144}, lo, hi, true),
            "a link through a shut wall was let be (way_link_in_box in way_hands.cpp)");
  CHECK(sb::way_link_in_box({-1232, -112, 1144}, {-1168, -112, 1144}, lo, hi, true));
  // A short link into the rim node (shorter than the 8 units between the points looked at) is
  // into the box: shut.
  CHECK_MSG(sb::way_link_in_box({-1206, -112, 1144}, rim, lo, hi, true),
            "a link into a node inside a shut wall's box was let be: its end counts "
            "(way_link_in_box in way_hands.cpp)");
  // A link out of a node deep in the box (past the rim) is shut: it stands where the wall is.
  CHECK_MSG(sb::way_link_in_box({-1182, -60, 1144}, {-1182, -92, 1144}, lo, hi, true),
            "a link out of a node deep in a shut wall's box was let be: only a start at the rim "
            "is left out (way_link_in_box in way_hands.cpp)");
  // A door's rim (not a wall that goes) keeps its start: the link out of it is shut.
  CHECK_MSG(sb::way_link_in_box(rim, {-1232, -112, 1144}, lo, hi, false),
            "a link out of a shut door's rim was let be: only a wall that goes frees its rim "
            "(way_link_in_box in way_hands.cpp)");
}

// A monster with less health than it once had is one to finish (`way_note_wound`).
TEST(a_monster_he_has_hurt_is_a_wounded_one) {
  sb::WayThrough w;
  w.prey_full.assign(8, 0);
  CHECK(!sb::way_note_wound(w, 3, 200));
  CHECK(sb::way_note_wound(w, 3, 112));
  CHECK(sb::way_note_wound(w, 3, 112));   // still, with nothing done to it since
  CHECK(!sb::way_note_wound(w, 4, 112));  // another is not
  CHECK(!sb::way_note_wound(w, 9, 1));    // nor one past the end
}

// A monster's chase clock runs on through a short break (`way_prey_run`): jail1's infantry behind
// the bars was turned to and from every plan, an explore between, and the old one-second gap
// started the clock again each time, so he chased it for minutes.
TEST(a_plan_holds_while_a_train_bears_him_across) {
  CHECK(!sb::way_ride_replans({100, 0, 0}, true, 60));
  CHECK(!sb::way_ride_replans({0, 0, 100}, true, 5));  // on his way up
  CHECK(sb::way_ride_replans({0, 0, 100}, true, 13));
  CHECK(!sb::way_ride_replans({}, true, 1));  // it stands: it may want its button
  CHECK(sb::way_ride_replans({}, true, 2));
  CHECK(!sb::way_ride_replans({}, false, 5));  // up a ladder
}

TEST(the_clocks_stop_while_he_waits_for_a_train_and_not_for_ever) {
  static const ge::shooter::BrushModel kModel{};
  sb::NavMover train;
  train.ent = 9;
  train.model = &kModel;
  train.stops = {{0, 0, 0}, {192, 0, 0}};
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].links = 1;
  sb::NavLink onto;
  onto.to = 1;
  onto.mover = 9;
  g.links = {onto};
  g.movers = {train};
  sb::Pilot p;
  p.g = &g;
  p.route = {0, 1};
  p.mode = sb::PilotMode::wait;
  const auto stood = [&](double seconds) {  // how far the step's clock was put on
    sb::WayThrough w;
    w.step_since = 100;
    for (int i = 0; i <= static_cast<int>(seconds); i++) sb::way_waits_ride(w, p, {}, 100 + i);
    return w.step_since - 100;
  };
  CHECK(stood(20) == 20);
  CHECK(stood(200) == sb::kWayRideWait_s);
  g.movers[0].calls.resize(1);  // a lift he has to call
  CHECK(stood(20) == 0);
  g.movers[0].calls.clear();
  p.mode = sb::PilotMode::walk;
  CHECK(stood(20) == 0);
}

TEST(a_chase_runs_on_through_a_short_break_and_not_through_another_monster_or_a_long_one) {
  CHECK(sb::way_prey_run(10, 7, 7, 10.5) == 0.5);  // chased last plan
  CHECK(sb::way_prey_run(10, 7, 7, 11.5) == 1.5);  // an explore between: still the same spell
  CHECK(sb::way_prey_run(10, 7, 7, 10 + sb::kWayPreyGap_s + 1) == 0);  // a long break: anew
  CHECK(sb::way_prey_run(10, 3, 7, 10.5) == 0);   // another monster a moment ago
  CHECK(sb::way_prey_run(-1, -1, 7, 10.5) == 0);  // none chased yet
}
