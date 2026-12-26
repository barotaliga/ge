// What lets him go on when something holds him up (bot/brain/way_hands.cpp `unwedge` and
// `way_closed_floors`, bot/brain/pilot_movers.cpp `pillar_by`): bodies he is wedged by are gone
// round, a corner with one way out is left by it, a slid leaf's edge is nowhere to stand, and a
// raised lift is stepped round like a pillar.
//
// ge:summary Coming free of bodies, corners, leaves and raised lifts
// ge:keywords unwedge wedged corner body leaf pillar way_closed_floors pillar_by test
// ge:skill shooterbots bots testing
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/map_nav.hpp"
#include "bot/brain/pilot_movers.hpp"
#include "bot/brain/way_gates.hpp"
#include "bot/brain/way_parts.hpp"
#include "bot/brain/way_through.hpp"
#include "check.hpp"
#include "shooter_loop_bench.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
namespace lb = ge::test::loop;

namespace {

struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{""}, sounds{""};
  std::string map_name = "test";
};

// Him at the origin on an open floor with `walls` (pairs of corners) round him, and a body more.
struct Floor {
  lb::Bench bench;
  std::unique_ptr<View> view;
  std::unique_ptr<sb::Fighter> f = std::make_unique<sb::Fighter>();
  int body = 0;
  explicit Floor(const std::vector<sh::Vec3f>& walls) {
    std::vector<sh::Brush> solids{lb::box({-1024, -1024, -64}, {1024, 1024, 0})};
    for (size_t i = 0; i + 1 < walls.size(); i += 2)
      solids.push_back(lb::box(walls[i], walls[i + 1]));
    bench.start(solids);
    body = sh::spawn_edict(bench.sv);
    view = std::make_unique<View>(bench.sv);
    sh::Edict& me = bench.ent(1);
    me.origin = {0, 0, 24};
    me.mins = sh::kPlayerMins;
    me.maxs = sh::kPlayerMaxs;
    me.health = 100;
    me.flags |= sh::kFlagOnGround;
  }
};

// Nodes joined by walks in a row, each way.
sb::NavGraph row(const std::vector<sh::Vec3f>& at) {
  sb::NavGraph g;
  for (size_t i = 0; i < at.size(); i++) {
    sb::NavNode n;
    n.origin = at[i];
    n.first_link = static_cast<int32_t>(g.links.size());
    for (const int d : {-1, 1}) {
      const int to = static_cast<int>(i) + d;
      if (to < 0 || to >= static_cast<int>(at.size())) continue;
      sb::NavLink l;
      l.to = to;
      g.links.push_back(l);
      n.links++;
    }
    g.nodes.push_back(n);
  }
  return g;
}

}  // namespace

TEST(a_body_that_holds_him_up_is_gone_round_until_it_moves) {
  Floor x({});
  sh::Edict& b = x.bench.ent(x.body);
  b.origin = {33, 0, 24};
  b.mins = sh::kPlayerMins;
  b.maxs = sh::kPlayerMaxs;
  b.solid = sh::kSolidBbox;
  b.health = 100;
  sb::MapNav nav;
  nav.graph = row({{0, 0, 24}, {32, 0, 24}, {64, 0, 24}, {96, 0, 24}});
  sb::WayThrough way;
  sb::Wedge w;
  const sb::BotView s(*x.view);
  sh::MoveCmd cmd;
  cmd.forward = 400;
  sb::unwedge(w, *x.f, s, 1, 0.1, cmd, false, &way);
  sb::unwedge(w, *x.f, s, 1, 2, cmd, false, &way);
  CHECK(way.bodies.empty());  // not at once: a shove may do
  cmd = {};
  cmd.forward = 400;
  sb::unwedge(w, *x.f, s, 1, 4, cmd, false, &way);
  CHECK_MSG(way.bodies.size() == 1, "a body he was wedged by for 3 s was not noted (unwedge)");
  sb::way_closed_floors(way, nav, s);
  CHECK_MSG(!way.closed_shut.empty(),
            "the walk through the body was left open (way_closed_floors)");
  b.origin.x += 200;  // it walks off: the way is open again
  sb::way_closed_floors(way, nav, s);
  CHECK(way.bodies.empty() && way.closed_shut.empty());
}

// Three seconds at a drawbridge with no key down, then off: no jump until he is stuck.
TEST(a_wait_is_not_being_stuck) {
  Floor x({});
  sb::Wedge w;
  const sb::BotView s(*x.view);
  double t = 0;
  for (int i = 0; i < 30; i++, t += 0.1) {
    sh::MoveCmd stand;
    sb::unwedge(w, *x.f, s, 1, t, stand, false);
  }
  sh::MoveCmd go;
  go.forward = 400;
  sb::unwedge(w, *x.f, s, 1, t, go, false);
  CHECK_MSG((go.buttons & sh::kButtonJump) == 0 && go.side == 0,
            "the first step after a wait was a shove (unwedge)");
  // Pressing on and going nowhere he is stuck, and shoves.
  for (int i = 0; i < 20; i++, t += 0.1) {
    go = {};
    go.forward = 400;
    sb::unwedge(w, *x.f, s, 1, t, go, false);
  }
  CHECK_MSG(w.shoves > 0, "stuck for two seconds he did not shove (unwedge)");
}

// lab's hanging prisoner: shoved aside and walking back at it he was never still, 40 units to and
// fro.
TEST(a_body_he_sways_before_is_gone_round_too) {
  Floor x({});
  sh::Edict& b = x.bench.ent(x.body);
  b.origin = {33, 0, 24};
  b.mins = sh::kPlayerMins;
  b.maxs = sh::kPlayerMaxs;
  b.solid = sh::kSolidSlidebox;
  b.health = 100;
  sb::WayThrough way;
  sb::Wedge w;
  const sb::BotView s(*x.view);
  sh::Edict& e = x.bench.sv.edicts[1];
  const sh::Vec3f from = e.origin;
  for (int i = 0; i <= 30; i++) {
    e.origin.y = from.y + ((i / 4) % 2 == 0 ? -20.0f : 20.0f);
    sh::MoveCmd cmd;
    cmd.forward = 400;
    sb::unwedge(w, *x.f, s, 1, 1 + 0.1 * i, cmd, false, &way);
    if (i == 20) CHECK(way.bodies.empty());  // two seconds of it: a shove may do
  }
  CHECK_MSG(way.bodies.size() == 1, "a body he swayed before for 3 s was not noted (body_sways)");
  // The one he fights is no obstacle to go round.
  x.f->bot.target = x.body;
  way.bodies.clear();
  w = {};
  for (int i = 0; i <= 40; i++) {
    e.origin.y = from.y + ((i / 4) % 2 == 0 ? -20.0f : 20.0f);
    sh::MoveCmd cmd;
    cmd.forward = 400;
    sb::unwedge(w, *x.f, s, 1, 10 + 0.1 * i, cmd, false, &way);
  }
  CHECK(way.bodies.empty());
}

TEST(under_a_roof_too_low_for_a_step_up_he_goes_on_ducked) {
  // hangar1's pipe: 2 units up at its mouth, under a roof a standing man fits below, but not a
  // step's height up, where a step is tried from.
  // As Quake II's traces are answered: a box is as high as it is asked (a hull knows one height).
  const auto pressing = [](float roof) {
    Floor x({});
    x.bench.sv.world_ctx = &roof;
    x.bench.sv.world_trace = [](const void* ctx, sh::Vec3f, sh::Vec3f, sh::Vec3f maxs,
                                sh::Vec3f end) {
      sh::HullTrace tr;
      tr.startsolid = end.z + maxs.z > *static_cast<const float*>(ctx);
      tr.fraction = 1;
      tr.endpos = end;
      return tr;
    };
    const sb::BotView s(*x.view);
    sb::Wedge w;
    sh::MoveCmd cmd;
    for (int i = 0; i < 2; i++) {
      cmd = {};
      cmd.forward = 400;
      sb::unwedge(w, *x.f, s, 1, 1 + i, cmd, false, nullptr);
    }
    return cmd.up;
  };
  CHECK_MSG(pressing(64) < 0, "held up under a low roof he did not duck (under_low_roof)");
  CHECK(pressing(128) >= 0);  // room for the step: something else holds him
}

TEST(a_corner_with_one_way_out_is_left_by_it) {
  // Walls to the east, north and south of him: only west is open, and he presses east.
  Floor x(
      {{17, -128, 0}, {64, 128, 128}, {-64, 17, 0}, {17, 64, 128}, {-64, -64, 0}, {17, -17, 128}});
  sb::Wedge w;
  const sb::BotView s(*x.view);
  bool west = false;
  for (int i = 0; i < 20; i++) {
    sh::MoveCmd cmd;  // facing east
    cmd.forward = 400;
    sb::unwedge(w, *x.f, s, 1, 0.1 + i, cmd);
    west = west || cmd.forward < -300;
  }
  CHECK_MSG(west, "wedged with both sides shut, he never tried the way behind him (unwedge)");
}

TEST(pinned_for_long_he_saves_his_ticks_for_one_long_command) {
  // hangar1's crack: walls on every side of him.
  Floor x({{17, -128, 0},
           {64, 128, 128},
           {-64, -128, 0},
           {-17, 128, 128},
           {-17, 17, 0},
           {17, 64, 128},
           {-17, -64, 0},
           {17, -17, 128}});
  sb::Wedge w;
  const sb::BotView s(*x.view);
  int longest = 0, sent = 0, given = 0;
  for (int i = 0; i < 10 * 72; i++) {
    sh::MoveCmd cmd;
    cmd.forward = 400;
    cmd.msec = 13;
    sb::unwedge(w, *x.f, s, 1, 0.1 + i / 72.0, cmd);
    if (i < 2 * 72) CHECK(cmd.msec == 13);  // not at once
    longest = std::max(longest, static_cast<int>(cmd.msec));
    sent += cmd.msec;
    given += 13;
  }
  CHECK_MSG(longest >= 50, "his longest command was " + std::to_string(longest) + " ms");
  CHECK(sent <= given);  // never more time than he had
}

TEST(a_leaf_open_for_good_shuts_the_floor_a_body_would_overlap_it_on) {
  Floor x({});
  sh::Edict& leaf = x.bench.ent(x.body);
  leaf.origin = {0, 64, 0};  // slid aside from where it spawned, and still
  leaf.absmin = {24, 8, 0};
  leaf.absmax = {40, 128, 128};
  sb::MapNav nav;
  // The middle node stands 8 clear of the leaf's end, half his body's width over it; the row past
  // it does not.
  nav.graph = row({{0, 0, 24}, {32, 0, 24}, {64, 0, 24}});
  sb::WayThrough way;
  way.leaves.push_back({x.body, {}, false, false, {}, {}});
  sb::way_closed_floors(way, nav, sb::BotView(*x.view));
  CHECK_MSG(way.closed_shut.size() == 2,
            "a node a slid leaf's edge overlaps a body on was left open (way_closed_floors)");
  nav.graph = row({{0, -8, 24}, {32, -8, 24}, {64, -8, 24}});  // 16 clear of it: a way past
  way.leaves[0].known = false;
  way.leaves[0].links.clear();
  way.leaves[0].froms.clear();
  sb::way_closed_floors(way, nav, sb::BotView(*x.view));
  CHECK(way.closed_shut.empty());
}

TEST(a_ladder_slid_up_into_place_is_no_wall_across_its_own_climb) {
  Floor x({});
  sh::Edict& leaf = x.bench.ent(x.body);
  leaf.origin = {0, 0, 160};  // up from where it spawned, and still
  leaf.absmin = {16, -32, 0};
  leaf.absmax = {32, 32, 200};
  sb::MapNav nav;
  nav.graph = row({{0, 0, 24}, {40, 0, 152}});
  sb::WayThrough way;
  way.leaves.push_back({x.body, {}, false, false, {}, {}});
  sb::way_closed_floors(way, nav, sb::BotView(*x.view));
  CHECK(way.closed_shut.size() == 2);  // another's climb it stands across
  for (sb::NavLink& l : nav.graph.links) l.mover = x.body;
  way.leaves[0].known = false;
  way.leaves[0].links.clear();
  way.leaves[0].froms.clear();
  sb::way_closed_floors(way, nav, sb::BotView(*x.view));
  CHECK_MSG(way.closed_shut.size() == 1,
            "the climb up a ladder that slid up was shut by it (way_closed_floors)");
}

// ware1's lift, its button at the foot with a crate come to rest against it.
TEST(a_lift_whose_button_a_crate_is_parked_against_is_shut_by_the_crate) {
  Floor x({});
  sb::NavMover::Call c;
  c.lo = {-16, -12, 0};
  c.hi = {16, 0, 32};
  c.into = {0, -1, 0};
  c.beside = true;
  CHECK(sb::way_call_blocked(c, {-33, 19, -8}, {49, 101, 76}));
  CHECK_MSG(!sb::way_call_blocked(c, {-33, 40, -8}, {49, 122, 76}), "room to stand between them");
  CHECK_MSG(!sb::way_call_blocked(c, {10, 19, -8}, {92, 101, 76}), "room before its other end");
  sb::NavGraph g = row({{0, -64, 24}, {0, -64, 272}});
  sb::NavMover lift;
  lift.ent = x.body + 1;
  lift.calls = {c};
  g.movers.push_back(lift);
  for (int k = 0; k < 2; k++) {
    g.nodes[static_cast<size_t>(k)].mover = lift.ent;
    g.nodes[static_cast<size_t>(k)].stop = k;
  }
  sh::Edict& crate = x.bench.ent(x.body);
  crate.modelindex = 1;
  crate.absmin = {-33, 19, -8};
  crate.absmax = {49, 101, 76};
  sb::WayThrough way;
  way.locked = {x.body};
  way.locked_at = {crate.origin};
  sb::way_parked_calls(way, g, sb::BotView(*x.view));
  sb::way_parked_calls(way, g, sb::BotView(*x.view));
  CHECK_MSG(
      way.crossings.size() == 1 && way.crossings[0].door == x.body && way.crossings[0].from == 0,
      "the ride up is not the parked crate's to open, once (way_parked_calls)");
  sb::WayStep st;
  st.doors = {x.body};
  CHECK_MSG(sb::way_unparks(way, st), "what sends the crate off is not pressed again");
  crate.absmin.y += 200;  // gone round
  crate.absmax.y += 200;
  sb::way_parked_calls(way, g, sb::BotView(*x.view));
  CHECK(!sb::way_unparks(way, st));
}

TEST(a_raised_lift_a_few_units_over_the_way_is_stepped_round) {
  const sh::BrushModel model;
  sb::NavGraph g = row({{0, 0, 24}, {32, 0, 24}});
  sb::NavMover lift;
  lift.ent = 5;
  lift.model = &model;
  lift.absmin = {-64, 10, -120};
  lift.absmax = {96, 138, 0};  // sunk: its top is the floor the nodes were laid on
  g.movers.push_back(lift);
  sb::Pilot p;
  p.g = &g;
  sb::PilotSense s;
  const std::vector<sh::Brush> floor{lb::box({-1024, -1024, -64}, {1024, 1024, 0})};
  const sh::HullData point = sh::build_point_hull(floor);
  const sh::HullData clip = sh::build_box_hull(floor, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.solids[0].mins = {-1024, -1024, -64};
  world.solids[0].maxs = {1024, 1024, 0};
  world.count = 1;
  s.world = &world;
  std::vector<sb::NavMover> now{lift};
  s.movers = now;
  CHECK(length(sb::pilot_parts::pillar_by(p, s, lift, 0, 1)) == 0);  // at rest: nothing in the way
  now[0].absmin.z += 120;
  now[0].absmax.z += 120;
  const sh::Vec3f by = sb::pilot_parts::pillar_by(p, s, lift, 0, 1);
  CHECK_MSG(by.x == 0 && by.y < -5 && by.y > -16,
            "a raised lift 6 units over the way was not stepped round to the side (pillar_by)");
  // And a walk along its foot that is a link of its own is not waited for it to sink: he stood 4
  // minutes by one that nobody would call down.
  g.movers[0].sinks = true;
  p.set.under_plat = true;
  sb::NavLink l = g.links[0];
  l.mover = 5;
  CHECK_MSG(!sb::pilot_parts::mover_in_way(p, s, l, 0, 1),
            "a raised lift he walks round was waited for (mover_in_way)");
  now[0].absmin.y -= 40;  // well over it: no step aside clears it
  CHECK(length(sb::pilot_parts::pillar_by(p, s, lift, 0, 1)) == 0);
}

TEST(a_wall_put_up_across_the_way_shuts_it_and_is_its_buttons_door) {
  Floor x({});
  x.view->models.push_back("*7");
  sb::NavGraph g = row({{0, 0, 24}, {32, 0, 24}, {96, 0, 24}, {128, 0, 24}});
  sb::WayThrough way;
  way.steps.emplace_back();
  way.raised.push_back({"*7", {0}, -1});
  sb::way_raised_walls(way, *x.f, g, sb::BotView(*x.view));
  CHECK_MSG(way.locked.empty() && way.raised.size() == 1, "a wall that is off was taken for shut");
  sh::Edict& wall = x.bench.ent(x.body);
  wall.modelindex = static_cast<int>(x.view->models.size()) - 1;
  wall.absmin = {60, -128, 0};
  wall.absmax = {68, 128, 128};
  sb::way_raised_walls(way, *x.f, g, sb::BotView(*x.view));
  CHECK(way.raised.empty());
  CHECK_MSG(way.locked.size() == 1 && way.locked[0] == x.body,
            "a wall seen standing up joined no locked doors (way_raised_walls)");
  CHECK_MSG(way.crossings.size() == 2, "the walk through it is not shut each way, and only that");
  CHECK_MSG(way.steps[0].doors.size() == 1,
            "the step that put it up does not know it for its door");
}

TEST(a_wall_put_up_as_a_floor_is_open_once_its_button_is_pressed) {
  Floor x({});
  const sb::NavGraph g = row({{0, 0, 24}, {32, 0, 24}});
  sb::MapNav nav;
  sb::NavBridge bridge;
  bridge.ent = 900;  // a slot no entity has: the server shows no wall that is off
  bridge.wall = 7;
  bridge.nodes = {1};
  nav.bridges.push_back(bridge);
  sb::WayThrough way;
  way.node_door.assign(g.nodes.size(), -1);
  way.steps.emplace_back();
  CHECK(sb::way_wall_floor(way, nav, "*8") == -1);
  way.raised.push_back({"*7", {0}, sb::way_wall_floor(way, nav, "*7")});
  CHECK(way.locked.size() == 1 && way.node_door[1] == 900);
  sb::way_raised_walls(way, *x.f, g, sb::BotView(*x.view));
  CHECK_MSG(!sb::way_parts::locked_moved(way, sb::BotView(*x.view), 0),
            "a bridge not yet up was taken for a floor");
  way.steps[0].done = true;
  sb::way_raised_walls(way, *x.f, g, sb::BotView(*x.view));
  CHECK(way.raised.empty());
  CHECK_MSG(sb::way_parts::locked_moved(way, sb::BotView(*x.view), 0),
            "its button pressed, the bridge is still shut to him");
}
