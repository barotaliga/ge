// Quake II's monsters' mind (games/shooters_edge/games/q2/defs/q2_monster_mind.hpp): the decisions
// Quake II's rules and the classic campaign wearing Quake II's monsters both take. Each rule is
// held on its own here; the monsters at work are held by shooters_edge_q2_monsters_test.cpp and the
// campaign's by shooters_edge_campaign_rules_test.cpp.
//
// ge:summary Tests Quake II's monster mind: sight, attacks, picks, loops, fights, chase, ducks
// ge:keywords q2 monster-mind test attack-chance pick-ranged sight infighting leap-test
// ge:keywords dodge duck run-and-shoot side-step side_point
// ge:skill testing shooter
#include <string_view>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_kinds.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_mind.hpp"

namespace gc = ge::classic;

namespace {

using namespace ge::classic;
using gc::q2_mind::Range;

// A draw that hands out the numbers given, in turn, and counts them.
struct Draws {
  std::vector<double> next;
  size_t used = 0;
  double operator()() { return next[used++]; }
};

const gc::roster::Kind& kind(std::string_view classname) {
  for (const gc::roster::Kind& k : gc::roster::kKinds)
    if (classname == k.classname) return k;
  CHECK(false);
  return gc::roster::kKinds[0];
}

TEST(the_ranges_are_80_500_and_1000) {
  CHECK(gc::q2_mind::range_of(79.9f) == Range::melee);
  CHECK(gc::q2_mind::range_of(80) == Range::near);
  CHECK(gc::q2_mind::range_of(499) == Range::near);
  CHECK(gc::q2_mind::range_of(500) == Range::mid);
  CHECK(gc::q2_mind::range_of(1000) == Range::far);
}

TEST(sight_needs_a_clear_line_and_in_front_but_close_by_or_hunted) {
  gc::q2_mind::Sighting s{Range::mid, true, false, false, false};
  CHECK(!gc::q2_mind::sees(s));  // behind it, mid range
  s.ahead = true;
  CHECK(gc::q2_mind::sees(s));
  s.clear = false;
  CHECK(!gc::q2_mind::sees(s));  // never through a wall
  s = {Range::melee, true, false, false, false};
  CHECK(gc::q2_mind::sees(s));  // close by: whichever way it faces
  s = {Range::near, true, false, true, false};
  CHECK(gc::q2_mind::sees(s));  // near and he just fired
  s = {Range::near, true, true, false, false};
  CHECK(gc::q2_mind::sees(s));  // near and already its foe
  s = {Range::far, true, true, true, true};
  CHECK(!gc::q2_mind::sees(s));
}

TEST(facing_is_within_45_degrees_round_the_turn) {
  CHECK(gc::q2_mind::faces(350, 30));
  CHECK(!gc::q2_mind::faces(350, 40));
  CHECK(gc::q2_mind::faces(90, 135));
}

TEST(the_attack_chance_by_range_and_skill) {
  CHECK(gc::q2_mind::attack_chance(gc::roster::Test::usual, false, Range::near, 1) == 0.1);
  CHECK(gc::q2_mind::attack_chance(gc::roster::Test::usual, false, Range::near, 0) == 0.05);
  CHECK(gc::q2_mind::attack_chance(gc::roster::Test::usual, false, Range::mid, 3) == 0.04);
  CHECK(gc::q2_mind::attack_chance(gc::roster::Test::usual, true, Range::mid, 1) == 0.4);
  CHECK(gc::q2_mind::attack_chance(gc::roster::Test::hover, false, Range::mid, 0) == 0.8);
  CHECK(gc::q2_mind::attack_chance(gc::roster::Test::rider, false, Range::near, 3) == 0.4);
}

TEST(a_blow_is_let_go_three_times_in_four_only_at_the_easiest_skill) {
  Draws d{{0.5}};
  CHECK(gc::q2_mind::blow_skipped(gc::roster::Test::usual, 0, d));
  CHECK(d.used == 1);
  CHECK(!gc::q2_mind::blow_skipped(gc::roster::Test::usual, 1, d));
  CHECK(d.used == 1);  // no draw above it
  CHECK(!gc::q2_mind::blow_skipped(gc::roster::Test::hover, 0, d));
}

TEST(the_tank_picks_by_range_and_the_rest_by_weight) {
  const gc::roster::Kind& tank = kind("monster_tank");
  Draws d{{0.3, 0.3, 0.9, 0.5}};
  CHECK(gc::q2_mind::pick_ranged(tank, 100, d) == 4);  // within 125: the gun 60% of the time
  CHECK(gc::q2_mind::pick_ranged(tank, 200, d) == 4);  // within 250: even
  CHECK(gc::q2_mind::pick_ranged(tank, 200, d) == 2);
  CHECK(gc::q2_mind::pick_ranged(tank, 600, d) == 3);  // a third each farther
  const gc::roster::Kind& soldier = kind("monster_soldier");
  Draws one{{0.99}};
  CHECK(gc::q2_mind::pick_ranged(soldier, 300, one) == 2);  // its one shot
}

TEST(a_loop_goes_on_by_its_chance_only_while_its_foe_is_in_reach) {
  gc::roster::Attack a;
  a.again = 0.5f;
  gc::q2_mind::Loop l;
  l.foe_alive = true;
  l.clear = true;
  Draws d{{0.4, 0.6}};
  CHECK(gc::q2_mind::goes_on(a, l, d));
  CHECK(!gc::q2_mind::goes_on(a, l, d));
  l.clear = false;
  CHECK(!gc::q2_mind::goes_on(a, l, d));  // no line: no draw, no loop
  l.blow = true;
  l.range = Range::near;
  CHECK(!gc::q2_mind::goes_on(a, l, d));  // a blow out of reach
  l.mutant = true;
  l.skill = 3;
  Draws m{{0.1}};
  CHECK(gc::q2_mind::goes_on(a, l, m));  // but the mutant's at skill 3
  a.again_skill = 2;
  l.skill = 1;
  CHECK(!gc::q2_mind::goes_on(a, l, m));
}

TEST(the_mutant_leaps_at_a_foe_level_with_it_and_100_away) {
  Draws d{{0.05, 0.05, 0.05}};
  CHECK(gc::q2_mind::leap_test(-24, 32, -24, 56, 150, d));
  CHECK(!gc::q2_mind::leap_test(-24, 32, -24, 56, 90, d));    // too near
  CHECK(!gc::q2_mind::leap_test(100, 156, -24, 56, 150, d));  // far above him
  CHECK(d.used == 1);
}

TEST(hurt_by_another_monster_it_turns_on_one_unlike_it_or_joins_it) {
  gc::q2_mind::Attacker a;
  a.alike = true;
  CHECK(gc::q2_mind::infight(a) ==
        gc::q2_mind::Turn::attacker);  // another kind, walking as it does
  a.same_kind = true;
  CHECK(gc::q2_mind::infight(a) == gc::q2_mind::Turn::none);
  a.has_live_foe = true;
  CHECK(gc::q2_mind::infight(a) == gc::q2_mind::Turn::attackers_foe);  // its own kind: joins it
  a.same_kind = false;
  a.heavy = true;
  CHECK(gc::q2_mind::infight(a) ==
        gc::q2_mind::Turn::attackers_foe);  // a tank's shot starts no fight
  a.aiming_at_me = true;
  CHECK(gc::q2_mind::infight(a) == gc::q2_mind::Turn::attacker);
  CHECK(gc::q2_mind::heavy("monster_tank_commander"));
  CHECK(!gc::q2_mind::heavy("monster_gunner"));
}

TEST(the_next_mark_is_the_first_newer_than_its_last_look) {
  const double times[gc::q2_mind::kTrailMarks] = {5, 6, 7, 0, 0, 0, 0, 4};  // head 7: 4, 5, 6, 7
  const auto all = [](int) { return true; };
  CHECK(gc::q2_mind::next_mark(times, 7, 4.5, false, all) == 0);
  CHECK(gc::q2_mind::next_mark(times, 7, 7, false, all) == -1);
  // From the last sighting, the one before it when only that one is in sight.
  const auto only_7 = [](int i) { return i == 7; };
  CHECK(gc::q2_mind::next_mark(times, 7, 4.5, true, only_7) == 7);
  CHECK(gc::q2_mind::newest_mark(7) == 6);
}

TEST(a_shot_is_offered_always_but_at_skill_0_one_in_four) {
  Draws d{{0.3, 0.2}};
  CHECK(gc::q2_mind::dodge_offered(1, d));
  CHECK(d.used == 0);  // no draw above the easiest skill
  CHECK(!gc::q2_mind::dodge_offered(0, d));
  CHECK(gc::q2_mind::dodge_offered(0, d));
  CHECK(gc::q2_mind::dodge_eta(530, 16, 1000) == 0.514);
}

TEST(one_offered_shot_in_four_is_ducked_a_soldier_holding_past_it) {
  Draws d{{0.25, 0.26}};
  CHECK(gc::q2_mind::dodges(d));
  CHECK(!gc::q2_mind::dodges(d));
  Draws s{{0.5, 0.5}};
  gc::q2_mind::DuckPlan p = gc::q2_mind::duck_plan(true, false, 1, 10, 0.5, s);
  CHECK(p.hold == 10.8 && !p.shoots);  // a third of the time at skill 1
  p = gc::q2_mind::duck_plan(true, false, 2, 10, 0.5, s);
  CHECK(p.shoots);  // two thirds above
  p = gc::q2_mind::duck_plan(true, false, 0, 10, 0.5, s);
  CHECK(p.hold < 0 && !p.shoots && s.used == 2);  // the easiest: its own hold, no draw
  p = gc::q2_mind::duck_plan(false, true, 0, 10, 0.5, s);
  CHECK(p.hold == 11);  // the brain's
}

TEST(a_duck_is_held_low_and_the_duck_that_shoots_goes_round) {
  const gc::roster::Duck& d =
      gc::roster::kDucks[1];  // the soldier's: down 0, held 1, up 3, 5 frames
  CHECK(gc::q2_mind::duck_next(d, 0, false, 5, 6) == 1);
  CHECK(gc::q2_mind::duck_next(d, 1, false, 5, 6) == 1);  // held
  CHECK(gc::q2_mind::duck_next(d, 1, false, 6, 6) == 2);
  CHECK(gc::q2_mind::duck_next(d, 4, false, 6, 6) == -1);
  const gc::roster::Duck& ds = gc::roster::kDuckShoot;
  CHECK(gc::q2_mind::duck_next(ds, gc::roster::kDuckShootLoop, true, 5, 6) == ds.down);
  CHECK(gc::q2_mind::duck_next(ds, gc::roster::kDuckShootLoop, true, 5.7, 6) ==
        gc::roster::kDuckShootLoop + 1);
}

TEST(a_soldier_fires_on_the_run_from_500_off_above_the_easiest_skill) {
  Draws d{{0.4, 0.6}};
  CHECK(!gc::q2_mind::runs_and_shoots(true, 0, 900, d));
  CHECK(!gc::q2_mind::runs_and_shoots(true, 1, 499, d));
  CHECK(d.used == 0);
  CHECK(gc::q2_mind::runs_and_shoots(true, 1, 500, d));
  CHECK(!gc::q2_mind::runs_and_shoots(true, 1, 500, d));
  CHECK(gc::q2_mind::run_shoot_next(3, 1, true, 900) == 4);
  CHECK(gc::q2_mind::run_shoot_next(gc::q2_mind::kRunShootLast, 2, true, 900) == -1);
  CHECK(gc::q2_mind::run_shoot_next(gc::q2_mind::kRunShootLast, 3, true, 900) ==
        gc::q2_mind::kRunShootAgain);
  CHECK(gc::q2_mind::run_shoot_next(gc::q2_mind::kRunShootLast, 3, true, 400) == -1);
}

struct Chase {
  bool lost = false, on_trail = false, side_step = false;
  float goal = 0, real_goal = 0;
  double search_time = 0, trail_time = 0;
};

struct Field {  // a line: the monster at `at`, marks at 100, 200, 300
  float at = 0, sighting = 50, foe = 900, faced = -1;
  double t = 0;
  double now() const { return t; }
  float last_sight() const { return sighting; }
  float foe_at() const { return foe; }
  bool far_from(float goal) const { return (goal > at ? goal - at : at - goal) > 10; }
  int next_mark(bool) const { return t < 30 ? 0 : -1; }
  float mark_at(int) const { return 100; }
  double mark_time(int) const { return 3; }
  float mark_yaw(int) const { return 90; }
  void face(float yaw) { faced = yaw; }
  void correct() {}
};

struct P {  // a point in the plan
  float x = 0, y = 0, z = 0;
  P operator+(P o) const { return {x + o.x, y + o.y, z + o.z}; }
  P operator-(P o) const { return {x - o.x, y - o.y, z - o.z}; }
  P operator*(float k) const { return {x * k, y * k, z * k}; }
};

struct Block {  // its way along +x blocked half way; the left (+y) and right (-y) by these
  float ahead = 0.5f, left = 1, right = 0.3f;
  int swept = 0;
  float sweep(P to) {
    swept++;
    return to.y > 0 ? left : to.y < 0 ? right : ahead;
  }
  static float length(P v) { return v.x; }  // along +x only, here
  static void axes(P, P& forward, P& right) {
    forward = {1, 0, 0};
    right = {0, -1, 0};
  }
};

TEST(a_blocked_goal_is_stepped_round_on_the_clearer_side_held_to_half_its_reach) {
  P side;
  Block w;
  CHECK(gc::q2_mind::side_point(P{}, P{100, 0, 40}, w, side));  // half way: points 75 on, 16 aside
  CHECK(side.x == 75 && side.y == 16 && side.z == 0);  // the left, clear, at its own height
  CHECK(w.swept == 3);
  w = {0.5f, 0.8f, 0.9f};
  CHECK(gc::q2_mind::side_point(P{}, P{100, 0, 0}, w, side));  // the right farther: held to half
  CHECK(side.x == 75 * 0.45f && side.y == -16 * 0.45f);
  w = {0.5f, 0.6f, 0.6f};  // neither gets as far as the way ahead (2/3 of its way)
  CHECK(!gc::q2_mind::side_point(P{}, P{100, 0, 0}, w, side));
  w = {1, 0, 0};
  CHECK(!gc::q2_mind::side_point(P{}, P{100, 0, 0}, w, side));  // clear: no step
  CHECK(w.swept == 1);
}

TEST(where_a_shot_lands_is_heard_only_with_no_enemy_and_no_ambush) {
  CHECK(gc::q2_mind::hears_impact(false, false));
  CHECK(!gc::q2_mind::hears_impact(true, false));
  CHECK(!gc::q2_mind::hears_impact(false, true));
  CHECK(gc::q2_mind::kHeardFor == 0.2);
}

TEST(the_chase_goes_to_the_last_sighting_then_the_trail_then_at_him) {
  Chase c;
  Field w;
  gc::q2_mind::pursue(c, w);  // lost: to where it saw him
  CHECK(c.lost && c.goal == 50);
  w.at = 50;
  w.t = 1;
  gc::q2_mind::pursue(c, w);  // there: a search, the trail's mark
  CHECK(c.on_trail && c.goal == 100 && w.faced == 90 && c.search_time == 6);
  w.t = 27;
  gc::q2_mind::pursue(c, w);  // 20 s past the search: straight at him
  CHECK(c.goal == 900 && c.search_time == 0);
}

}  // namespace
