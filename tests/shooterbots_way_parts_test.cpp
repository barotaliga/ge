// The way through's shared parts (bot/brain/way_parts.hpp): the idle clock that starts
// the hopeful spell (every door taken as open for a while) runs only while he has nothing to do. A
// clock left running from an earlier spell set the doors open the first moment city1's bot fell
// off his graph on the way to a button, and he waited at the secret door the button opens instead.
// A step given up for good gets one more try from somewhere far from where it was given up, once
// (hangar1's secret wall, left twice from the pool under it while the climb out failed).
// A button whose node he has not reached for a while is pressed from another node that sees it,
// but only for a door worth opening and never on the full run (e1m1's pool button, r2m5's high
// one).
//
// ge:summary Tests for the way through's idle clock and the step given up and tried again
// ge:keywords test way_parts way_idle idle hopeful city1 way_forgive given-up hangar1
// ge:keywords way_button_nodes press-nodes e1m1 way_shot_spot shot-spot flyer way_dry_node fish
// ge:keywords way_leave_prey pack zombie e1m3 way_button_opens button-door e1m8
// ge:skill shooterbots testing
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/way_parts.hpp"
#include "check.hpp"
#include "shooter/rules_world.hpp"
#include "shooter/server.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
namespace wp = ge::shooterbots::way_parts;

TEST(the_idle_clock_starts_when_nothing_is_left_and_keeps_its_start) {
  CHECK(wp::way_idle(-1, false, 10) == 10);
  CHECK(wp::way_idle(10, false, 14) == 10);
}

TEST(something_to_do_stops_the_idle_clock_so_a_later_spell_starts_afresh) {
  double since = wp::way_idle(-1, false, 10);  // nothing to do at 10 s
  since = wp::way_idle(since, true, 12);       // a button to press from 12 s
  CHECK(since < 0);
  since = wp::way_idle(since, false, 200);  // off the graph a moment at 200 s
  CHECK(since == 200);                      // idle 0 s, not 190: no hopeful spell yet
}

namespace {

ge::shooterbots::NavGraph two_places() {
  ge::shooterbots::NavGraph g;
  g.nodes.resize(3);
  g.nodes[0].origin = {1104, -816, 1128};  // hangar1's pool, under the wall
  g.nodes[1].origin = {1120, -800, 1128};  // beside it
  g.nodes[2].origin = {880, -464, 1432};   // the floor by the wall, out of the pool
  return g;
}

}  // namespace

TEST(a_step_given_up_is_tried_once_more_from_far_off_but_not_from_where_it_was_left) {
  const ge::shooterbots::NavGraph g = two_places();
  ge::shooterbots::WayStep st;
  st.left_until = ge::shooterbots::kWayForever;
  st.tries = ge::shooterbots::kWayTries;
  st.given_from = 0;
  CHECK(!wp::way_forgive(st, g, 1));  // still by the pool
  CHECK(st.left_until >= ge::shooterbots::kWayForever);
  CHECK(wp::way_forgive(st, g, 2));  // out on the floor
  CHECK(st.left_until < 0);
  CHECK(st.tries == ge::shooterbots::kWayTries - 1);  // one more leave gives it up again
  st.left_until = ge::shooterbots::kWayForever;
  st.given_from = 2;
  CHECK(!wp::way_forgive(st, g, 0));  // once only
}

TEST(a_step_only_left_a_while_or_given_up_from_nowhere_is_not_forgiven) {
  const ge::shooterbots::NavGraph g = two_places();
  ge::shooterbots::WayStep st;
  st.left_until = 100;  // left a while: its time comes back on its own
  st.given_from = 0;
  CHECK(!wp::way_forgive(st, g, 2));
  st.left_until = ge::shooterbots::kWayForever;
  st.given_from = -1;
  CHECK(!wp::way_forgive(st, g, 2));
  st.given_from = 0;
  CHECK(!wp::way_forgive(st, g, -1));
}

namespace {

// e1m1's pool button: its node 0 is on the sill he cannot reach once he is in the water; node 1, by
// the pool's side, presses it as well.
struct PoolButton {
  ge::shooterbots::WayThrough w;
  ge::shooterbots::Fighter f;
  PoolButton() {
    ge::shooterbots::WayStep st;
    st.kind = ge::shooterbots::WayKind::button;
    st.button = 0;
    st.node = 0;
    st.doors = {7};
    w.steps.push_back(st);
    w.locked = {7};
    w.gain = {12};
    w.search.reset(2);
    w.search.seed(1);  // he reaches node 1 only
    f.button_spots.resize(1);
    f.button_spots[0].press_nodes = {0, 1};
  }
};

}  // namespace

TEST(a_button_out_of_reach_a_while_moves_to_another_node_it_is_pressed_from) {
  PoolButton p;
  wp::way_button_nodes(p.w, p.f, 100);
  CHECK(p.w.steps[0].node == 0);  // the clock starts
  wp::way_button_nodes(p.w, p.f, 100 + ge::shooterbots::kWayButtonAway_s - 1);
  CHECK(p.w.steps[0].node == 0);  // not yet: he may only be falling past it
  wp::way_button_nodes(p.w, p.f, 100 + ge::shooterbots::kWayButtonAway_s);
  CHECK(p.w.steps[0].node == 1);
  CHECK(p.w.steps[0].away_since < 0);
}

TEST(a_button_is_not_moved_for_a_door_worth_nothing_or_on_the_full_run) {
  PoolButton p;
  p.w.gain = {0};  // its door opens on nothing new
  wp::way_button_nodes(p.w, p.f, 0);
  wp::way_button_nodes(p.w, p.f, 2 * ge::shooterbots::kWayButtonAway_s);
  CHECK(p.w.steps[0].node == 0);
  PoolButton q;
  q.w.complete = true;  // the 100% run presses every button where it stands
  wp::way_button_nodes(q.w, q.f, 0);
  wp::way_button_nodes(q.w, q.f, 2 * ge::shooterbots::kWayButtonAway_s);
  CHECK(q.w.steps[0].node == 0);
}

namespace {

// The least a BotView reads: the server's entities and the names.
struct Rules {
  ge::shooter::Server sv;
  ge::shooter::RulesWorld world;
  std::vector<std::string> models{""}, sounds{""};
  std::string map_name = "test";
};

std::unique_ptr<Rules> one_monster(int flags) {
  auto r = std::make_unique<Rules>();
  r->sv.set.maxclients = 1;
  r->sv.edicts.assign(4, ge::shooter::Edict{});
  r->sv.num_edicts = 4;
  ge::shooter::Edict& m = r->sv.edicts[3];
  m.solid = ge::shooter::kSolidSlidebox;
  m.flags = flags | ge::shooter::kFlagMonster;
  m.health = 50;
  return r;
}

}  // namespace

TEST(a_monster_on_no_reached_node_is_shot_from_the_spot_found_and_a_flyer_is_not_chased) {
  ge::shooterbots::NavGraph g = two_places();
  ge::shooterbots::WayThrough w;
  w.prey_spot.assign(4, -1);
  w.prey_spot_at.assign(4, -ge::shooterbots::kWayForever);
  const auto reach = [](int32_t n) { return n == 2; };
  // A scrag (it flies): never given a spot, so he fights it where it comes.
  auto r = one_monster(ge::shooter::kFlagFly);
  const ge::shooterbots::BotView flyer(*r);
  CHECK(wp::way_shot_spot(w, g, flyer, 3, reach, 10) == -1);
  // One on a ledge whose spot was found a moment ago: that spot, while he still reaches it, and
  // none once he no longer does, until it is looked for again.
  auto q = one_monster(0);
  const ge::shooterbots::BotView ledge(*q);
  w.prey_spot[3] = 2;
  w.prey_spot_at[3] = 20;
  CHECK(wp::way_shot_spot(w, g, ledge, 3, reach, 21) == 2);
  CHECK(wp::way_shot_spot(w, g, ledge, 3, [](int32_t) { return false; }, 22) == -1);
}

TEST(a_fish_is_shot_from_the_nearest_dry_node_reached_and_from_none_when_all_are_wet) {
  namespace sb = ge::shooterbots;
  sb::NavGraph g;
  g.nodes.resize(3);
  g.nodes[0].origin = {0, 0, 0};      // the bank
  g.nodes[1].origin = {100, 0, -64};  // in the pool
  g.nodes[2].origin = {400, 0, 0};    // the far bank
  const auto all = [](int32_t) { return true; };
  const ge::shooter::Vec3f fish{120, 0, -80};
  const std::vector<uint8_t> wet{0, 1, 0};
  CHECK(wp::way_dry_node(g, wet, 1, fish, all) == 0);
  CHECK(wp::way_dry_node(g, wet, 1, fish, [](int32_t k) { return k != 0; }) == 2);
  CHECK(wp::way_dry_node(g, wet, 0, fish, all) == 0);  // a dry node is its own
  const std::vector<uint8_t> all_wet{1, 1, 1};
  CHECK(wp::way_dry_node(g, all_wet, 1, fish, all) == -1);
}

TEST(a_monster_left_is_left_with_the_pack_fought_from_the_same_node_and_no_other) {
  ge::shooterbots::WayThrough w;
  w.prey_tries.assign(8, 0);
  w.prey_left.assign(8, 0);
  // Zombies 3, 4 and 5 shot from node 20 (one spot by their ledge); 6 fought at node 21.
  const std::vector<std::pair<int, int32_t>> preys{{3, 20}, {4, 20}, {5, 20}, {6, 21}};
  wp::way_leave_prey(w, preys, 4, 100);
  CHECK(w.prey_tries[4] == 1);
  CHECK(w.prey_left[4] == 100 + ge::shooterbots::kWayRetry_s);
  CHECK(w.prey_left[3] == 100 + ge::shooterbots::kWayRetry_s);  // the pack waits as long
  CHECK(w.prey_left[5] == 100 + ge::shooterbots::kWayRetry_s);
  CHECK(w.prey_tries[3] == 0);  // but keeps its own tries
  CHECK(w.prey_left[6] == 0);   // one elsewhere is still chased
  // Left a second time: given up for good, and the pack only waits again.
  wp::way_leave_prey(w, preys, 4, 200);
  CHECK(w.prey_left[4] == ge::shooterbots::kWayForever);
  CHECK(w.prey_left[3] == 200 + ge::shooterbots::kWayRetry_s);
}

TEST(a_door_a_button_not_yet_pressed_opens_is_its_own_and_once_pressed_is_not) {
  namespace sb = ge::shooterbots;
  std::vector<sb::WayStep> steps(2);
  steps[0].kind = sb::WayKind::button;  // e1m8's button that opens the bars over the key
  steps[0].doors = {147};
  steps[1].kind = sb::WayKind::trigger;  // a trigger's doors are not a button's
  steps[1].doors = {200};
  CHECK(wp::way_button_opens(steps, 147));
  CHECK(!wp::way_button_opens(steps, 200));
  CHECK(!wp::way_button_opens(steps, 5));
  steps[0].ever = true;  // pressed once: hoped open again like any other
  CHECK(!wp::way_button_opens(steps, 147));
}

TEST(a_door_opened_by_the_button_that_calls_a_lift_is_open_ahead_of_him_as_he_rides_up) {
  namespace sb = ge::shooterbots;
  const ge::shooter::BrushModel slab;
  std::vector<sb::NavMover> movers(2);
  movers[0].ent = 157;  // e3m4's last lift
  movers[0].model = &slab;
  movers[1].ent = 158;  // and the door at its top
  std::vector<sb::WayStep> steps(1);
  steps[0].kind = sb::WayKind::button;
  steps[0].doors = {157, 158};
  CHECK(!wp::way_door_coming(steps, movers, 158, 100));  // never pressed
  steps[0].pressed_at = 100;
  CHECK(wp::way_door_coming(steps, movers, 158, 104));
  CHECK(!wp::way_door_coming(steps, movers, 157, 104));  // the lift is no door
  CHECK(!wp::way_door_coming(steps, movers, 158, 109));  // shut again by now
  steps[0].doors = {158};  // no lift with it: it opens as he stands there
  CHECK(!wp::way_door_coming(steps, movers, 158, 104));
}

TEST(a_door_walked_into_for_a_while_or_left_off_his_plans_is_found_shut) {
  namespace sb = ge::shooterbots;
  sb::NavGraph g;
  g.nodes.resize(2);
  g.links.resize(1);
  g.links[0].to = 1;
  g.links[0].mover = 95;
  g.nodes[0].links = 1;
  sb::Pilot p;
  p.g = &g;
  p.route = {0, 1};
  p.mode = sb::PilotMode::wait;
  p.wait_s = 1;
  CHECK(!wp::way_waits_at(p, 95));
  p.wait_s = 4;
  CHECK(wp::way_waits_at(p, 95));
  CHECK(!wp::way_waits_at(p, 96));
  p.barred[0] = 96;
  CHECK(wp::way_waits_at(p, 96));
}

// jail3, in the middle of four maps: from jail4 the way back is to the one left longest ago.
TEST(of_the_ways_back_the_map_left_longest_ago_is_taken_first) {
  const std::vector<std::string> been = {"jail2", "jail3", "jail4"};
  ge::shooterbots::WayStep two, four, five;
  wp::way_note_been(been, "jail2", two);
  wp::way_note_been(been, "jail4", four);
  wp::way_note_been(been, "jail5", five);
  CHECK(two.revisit && four.revisit && !five.revisit);
  CHECK(wp::way_back_first(two, 60, four, 2));
  CHECK(!wp::way_back_first(four, 2, two, 60));
  CHECK(wp::way_back_first(two, 2, two, 60));  // two doors to one map: the nearer
  // He came from jail4 for something here that is done: back to it, however long ago jail2 was.
  CHECK(wp::way_back_first(four, 60, two, 2, 2));
  CHECK(!wp::way_back_first(two, 2, four, 60, 2));
}

// jail2's console: its button fires the flag that opens the pyramid on jail3, here through a relay.
TEST(a_button_that_opens_something_on_another_map_sends_him_back_to_it) {
  std::vector<sb::EntityBlock> blocks;
  std::string error;
  CHECK_MSG(sb::parse_entity_text(R"({
"classname" "trigger_relay"
"targetname" "t1"
"target" "t2"
}
{
"classname" "target_crosslevel_trigger"
"targetname" "t2"
"spawnflags" "1"
}
{
"classname" "func_door"
"targetname" "t3"
}
{
"classname" "trigger_once"
"targetname" "t4"
"target" "t5"
}
{
"classname" "trigger_counter"
"targetname" "t5"
"target" "t2"
})",
                                  blocks, error),
            error);
  CHECK(wp::way_sends_back(blocks, "t4"));  // a named trigger and a counter: cool1's drain
  CHECK(wp::way_sends_back(blocks, "t2"));
  CHECK(wp::way_sends_back(blocks, "t1"));
  CHECK(!wp::way_sends_back(blocks, "t3"));
  CHECK(!wp::way_sends_back(blocks, nullptr));
}

// security's cage under the way back up to jail3: a door that starts open, so none the way waits
// for.
TEST(a_door_that_starts_open_may_be_a_car) {
  const auto cage = [](const char* flags) {
    std::vector<sb::EntityBlock> blocks;
    std::string error;
    CHECK_MSG(sb::parse_entity_text((std::string(R"({
"classname" "worldspawn"
}
{
"classname" "func_door"
"model" "*62"
"targetname" "cage"
"angle" "-2"
"spawnflags" ")") + flags + R"("
}
)")
                                        .c_str(),
                                    blocks, error),
              error);
    return blocks;
  };
  const std::vector<sb::EntityBlock> open = cage("1");
  CHECK(wp::way_open_cars(open, "cage").size() == 1);
  CHECK(wp::way_open_cars(open, "other").empty());
  CHECK(wp::way_open_cars(open, nullptr).empty());
  CHECK(wp::way_open_cars(cage("0"), "cage").empty());  // shut at rest: its step's own door
}

// jail2's lift up to jail1: the strip that changes the map 240 over its floor, up its shaft.
TEST(a_strip_up_a_lifts_shaft_is_reached_by_its_ride) {
  const sh::Vec3f lo{-132, -1600, 72}, hi{132, -1440, 480};
  std::vector<ge::shooterbots::WayStep> steps(1);
  steps[0].kind = sb::WayKind::exit;
  steps[0].lo = {-136, -1600, 312};
  steps[0].hi = {144, -1480, 328};
  CHECK(!wp::way_strip_in_car(steps, lo, hi));  // a way on, not back: the exit's own rules
  steps[0].revisit = true;
  CHECK(wp::way_strip_in_car(steps, lo, hi));
  steps[0].lo.z = 80;  // at the floor: walked into
  steps[0].hi.z = 96;
  CHECK(!wp::way_strip_in_car(steps, lo, hi));
}

// power2's hidden door: the view gives a brush model's box in the world and not its own size, so
// from its origin the door beside him was 1200 units off and about to shut.
TEST(a_door_that_shuts_again_is_as_far_off_as_its_box_in_the_world) {
  namespace sb = ge::shooterbots;
  auto r = std::make_unique<Rules>();
  r->sv.set.maxclients = 1;
  r->sv.edicts.assign(4, ge::shooter::Edict{});
  r->sv.num_edicts = 4;
  ge::shooter::Edict& door = r->sv.edicts[3];
  door.solid = ge::shooter::kSolidBsp;
  door.absmin = {1160, -64, 0};
  door.absmax = {1240, 64, 128};
  const sb::BotView s(*r);
  sb::WayThrough w;
  w.locked = {3};
  w.openings.push_back({3, -1, 4, 2});  // it has stood open 4 s, twice
  const ge::shooter::Vec3f beside{1000, 0, 24}, far{0, 0, 24};
  CHECK(!wp::shuts_first(w, s, 0, true, 10, beside));
  CHECK(!wp::shuts_first(w, s, 0, true, 12, beside));
  CHECK(wp::shuts_first(w, s, 0, true, 10, far));
}

TEST(a_car_whose_button_is_pressed_is_called_before_it_leaves) {
  // city3's lift: its button stands beside the car and waits a second and a half.
  auto r = std::make_unique<Rules>();
  r->sv.set.maxclients = 1;
  r->sv.edicts.assign(5, sh::Edict{});
  r->sv.num_edicts = 5;
  const sb::BotView s(*r);
  sb::WayThrough w;
  w.cars = {3};
  w.car_calls = {{3, 4, {}}};
  CHECK(!wp::way_car_called(w, s, 3));
  r->sv.edicts[4].origin = {-3, 0, 0};  // pressed in
  CHECK(wp::way_car_called(w, s, 3));
  CHECK(!wp::way_car_called(w, s, 2));  // another car's
}

TEST(a_door_that_shuts_again_with_its_trigger_on_one_side_is_no_way_back_from_the_other) {
  // ware1's door out of its great hall: the strip that opens it lies on its north side alone.
  sb::NavGraph g;
  g.nodes.resize(3);
  g.nodes[0].origin = {0, -64, 0};  // south of it
  g.nodes[1].origin = {0, 0, 0};    // in it
  g.nodes[1].mover = 7;
  g.nodes[2].origin = {0, 64, 0};  // north of it
  g.links = {
      {.to = 1, .mover = 7}, {.to = 0, .mover = 7}, {.to = 2, .mover = 7}, {.to = 1, .mover = 7}};
  g.nodes[0].links = 1;
  g.nodes[1].first_link = 1;
  g.nodes[1].links = 2;
  g.nodes[2].first_link = 3;
  g.nodes[2].links = 1;
  sb::NavMover door;
  door.ent = 7;
  door.absmin = {-64, -16, -24};
  door.absmax = {64, 16, 100};
  g.movers = {door};
  sb::WayThrough w;
  w.locked = {7};
  w.locked_back = {3};  // open for three seconds
  sb::WayStep strip;
  strip.kind = sb::WayKind::trigger;
  strip.lo = {-64, 0, -24};
  strip.hi = {64, 96, 0};
  strip.doors = {7};
  w.steps = {strip};
  wp::way_one_sided(w, g);
  CHECK(w.one_sided == std::vector<int32_t>{0});  // into it from the south
  w.node_door.assign(3, -1);
  wp::reach_back(g, 2, {}, w.node_door, {}, w);
  CHECK(w.returns[1] && !w.returns[0]);
  // One that stays open, or with a button of its own as well, is a way back like any other.
  w.locked_back = {0};
  wp::way_one_sided(w, g);
  CHECK(w.one_sided.empty());
  w.locked_back = {3};
  strip.kind = sb::WayKind::button;
  w.steps.push_back(strip);
  wp::way_one_sided(w, g);
  CHECK(w.one_sided.empty());
  wp::reach_back(g, 2, {}, w.node_door, {}, w);
  CHECK(w.returns[0]);
}

TEST(a_way_down_a_deep_drop_is_told_from_one_down_a_slope_or_a_low_step) {
  // 0 on the rim, 1 a deep drop under it, 2 down a slope as deep, 3 a low drop from 2.
  sb::NavGraph g;
  const float z[] = {0, -100, -100, -140};
  for (int i = 0; i < 4; i++) {
    sb::NavNode n;
    n.origin = {64.f * static_cast<float>(i), 0, z[i]};
    n.first_link = static_cast<int32_t>(g.links.size());
    const auto link = [&](int32_t to, sb::NavKind kind) {
      sb::NavLink l;
      l.to = to;
      l.kind = kind;
      l.time_s = 1;
      g.links.push_back(l);
      n.links++;
    };
    if (i == 0) link(1, sb::NavKind::drop), link(2, sb::NavKind::walk);
    if (i == 2) link(3, sb::NavKind::drop);
    g.nodes.push_back(n);
  }
  ge::ai::Search search;
  sb::nav_reach(g, 0, search);
  CHECK(wp::way_down_a_drop(g, search, 1));
  CHECK(!wp::way_down_a_drop(g, search, 2));
  CHECK(!wp::way_down_a_drop(g, search, 3));
  CHECK(!wp::way_down_a_drop(g, search, 0));
}

TEST(sent_back_only_once_every_console_he_can_get_to_is_done) {
  std::vector<sb::WayStep> steps(3);
  CHECK(!wp::way_sent_back(steps));
  steps[0].sends_back = steps[1].sends_back = true;
  steps[0].node = steps[1].node = 4;
  steps[0].done = true;
  CHECK(!wp::way_sent_back(steps));
  steps[1].done = true;
  CHECK(wp::way_sent_back(steps));
}
