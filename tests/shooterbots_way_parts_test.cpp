// The way through's shared parts (plugins/shooterbots/way_parts.hpp): the idle clock that starts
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
// ge:keywords way_button_nodes press-nodes e1m1
// ge:skill shooterbots testing
#include "check.hpp"
#include "shooterbots/way_parts.hpp"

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
