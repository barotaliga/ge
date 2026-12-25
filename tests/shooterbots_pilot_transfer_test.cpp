// The hop from one moving platform onto another as it carries him past (bot/brain/
// pilot_transfer.cpp `transfer_hop`): hangar2's cog passes the great lift's side, and he steps and
// leaps over onto it from where he is, while the lift stands at its stop and not when it is about
// to leave or his own is too far off.
//
// ge:summary Tests: the hop onto a second platform he is carried past, and when it is not made
// ge:keywords test stepping_in_step platform_pace loader crane
// ge:keywords test brought_on foot_at_rim carried standing-jump
// ge:keywords test pilot transfer_hop transfer moving-platform two-platforms hop-across hangar2
// ge:skill shooterbots testing
#include <vector>

#include "bot/brain/pilot.hpp"
#include "bot/brain/pilot_movers.hpp"
#include "bot/brain/pilot_rim.hpp"
#include "bot/brain/pilot_step_parts.hpp"
#include "check.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/predict.hpp"
#include "shooter_loop_bench.hpp"
#include "shooterbots/nav.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace pp = sb::pilot_parts;
using ge::test::loop::box;

namespace {

// His platform, carried along x past a second, 48 of open shaft between their sides; he stands on
// the first at (x, 0), looking at the second across y.
struct Shaft {
  sh::HullData floor_clip = sh::build_box_hull({box({-1024, -1024, -1040}, {1024, 1024, -1024})},
                                               sh::kPlayerMins, sh::kPlayerMaxs);
  sh::ModelData near_top = sh::build_brush_model({box({-64, -64, -16}, {64, 64, 0})});
  sh::ModelData far_top = sh::build_brush_model({box({-128, -128, -16}, {128, 128, 0})});
  sh::BrushModel near_model = near_top.model(), far_model = far_top.model();
  sh::MoveWorld world;
  sb::NavGraph g;
  std::vector<sb::NavMover> now;
  sb::NavLink l;
  sb::Pilot p;
  sb::PilotSense s;

  // `stood_s`: how long the second has stood at its stop, where it waits for 3 s.
  explicit Shaft(float stood_s, float near_x = 0) {
    world.solids[0].clip_hull = floor_clip.hull();
    world.solids[0].point_hull = floor_clip.hull();
    world.solids[0].mins = {-1024, -1024, -1040};
    world.solids[0].maxs = {1024, 1024, -1024};
    world.count = 1;
    sb::NavMover near;
    near.ent = 5;
    near.model = &near_model;
    near.absmin = near_model.mins;
    near.absmax = near_model.maxs;
    near.stops = {{0, 0, 0}, {400, 0, 0}};
    near.stop_wait_s = {0, 0};
    sb::NavMover far = near;
    far.ent = 6;
    far.model = &far_model;
    far.stops = {{0, 240, 0}, {0, 240, 600}};
    far.stop_wait_s = {3, 3};
    far.rest = {0, 240, 0};
    far.absmin = far_model.mins + far.rest;
    far.absmax = far_model.maxs + far.rest;
    g.movers = {near, far};
    g.move.gravity = 800;
    g.nodes.resize(2);
    g.nodes[0].origin = {0, 0, 24};
    g.nodes[0].mover = 5;
    g.nodes[0].stop = 0;
    g.nodes[1].origin = {0, 240, 24};
    g.nodes[1].mover = 6;
    g.nodes[1].stop = 0;
    l.to = 1;
    l.kind = sb::NavKind::jump;
    l.mover = 6;
    l.stop = 0;
    now = g.movers;
    now[0].absmin.x += near_x;
    now[0].absmax.x += near_x;
    p.g = &g;
    p.route = {0, 1};
    p.clock_s = 100;
    p.movers_seen[0].ent = 5;
    p.movers_seen[0].at_s = 100;
    p.movers_seen[1].ent = 6;
    p.movers_seen[1].at_s = 100 - stood_s;
    s.world = &world;
    s.movers = now;
    s.onground = true;
    s.origin = {near_x, 40, 24};
    s.velocity = {0, 300, 0};
    p.yaw = 90;
  }
  bool hops(pp::Want& w) { return pp::transfer_hop(p, s, l, 0, 1, 14, w); }
};

}  // namespace

TEST(carried_past_a_platform_that_stands_he_leaps_over_onto_it) {
  Shaft shaft(0.5f);
  pp::Want w;
  CHECK(shaft.hops(w));
  CHECK_MSG(w.jump && w.forward == 1 && shaft.p.mode == sb::PilotMode::jump, "no leap");
  // In the air his keys stay on it.
  shaft.s.onground = false;
  shaft.s.origin = {0, 90, 60};
  shaft.p.clock_s += 0.2;
  w = {};
  CHECK(shaft.hops(w) && w.forward == 1 && !w.jump);
  // Down on its edge he is over: the route goes on from there, whatever place the link ends at.
  shaft.s.onground = true;
  shaft.s.origin = {0, 130, 24};
  shaft.p.clock_s += 1;
  w = {};
  CHECK(shaft.hops(w) && w.forward == 0 && !w.jump && shaft.p.k == 1 && !shaft.p.hop_across);
}

TEST(a_platform_about_to_leave_or_too_far_off_is_not_leapt_at) {
  pp::Want w;
  Shaft leaving(2.5f);
  CHECK(!leaving.hops(w) && !w.jump);
  Shaft past(0.5f, 300);  // carried on past its side
  CHECK(!past.hops(w) && !w.jump);
}

TEST(a_platform_that_never_waits_is_stepped_off_a_ledge_onto_as_it_comes_in) {
  // It runs along x past the ledge at 100 units/s; he stands 140 from where it turns.
  const auto steps = [](float off, float vel) {
    Shaft shaft(0);
    sb::NavMover& far = shaft.g.movers[1];
    far.stops = {{0, 240, 0}, {400, 240, 0}};
    far.stop_wait_s = {0, 0};
    far.speed = 100;
    shaft.g.nodes[0].mover = -1;
    shaft.g.nodes[0].origin = {0, 100, 70};
    shaft.l.kind = sb::NavKind::walk;
    shaft.now[1].absmin.x += off;
    shaft.now[1].absmax.x += off;
    shaft.p.movers_seen[1].vel = {vel, 0, 0};
    shaft.s.origin = {0, 100, 70};
    shaft.s.velocity = {0, 0, 0};
    return pp::stepping_in_step(shaft.p, shaft.s, shaft.l, 0, 1);
  };
  CHECK(steps(60, -100) == true);    // there as he comes down
  CHECK(steps(200, -100) == false);  // too early yet
  CHECK(steps(20, 100) == false);    // gone again before he is over it
}

TEST(a_jump_onto_a_platform_is_no_faster_than_its_top_can_stop) {
  const auto pace = [](float y) {
    Shaft shaft(0);
    shaft.g.move.air_accel = 1;  // Quake II's air: what he leaves at he lands at
    shaft.g.move.air_wish_cap = 0;
    shaft.g.nodes[1].origin.y = y;
    shaft.g.links = {shaft.l};
    shaft.g.nodes[0].first_link = 0;
    shaft.g.nodes[0].links = 1;
    shaft.s.origin = {0, y - 160, 24};
    return pp::platform_pace(shaft.p, shaft.s);
  };
  CHECK(pace(240) > 1000);  // half its top past the node: any run
  CHECK_MSG(pace(350) < 300, "left at " + std::to_string(pace(350)));
}

TEST(he_waits_for_a_transfer_where_he_leaves_from_as_his_platform_carries_it_along) {
  // Carried to x = 200: over a gap wider than a hop the leap across y starts at (200, 0) there,
  // its run 32 behind; over one a hop clears he waits beside it, 24 in from the side.
  const auto keys = [](float x, float y, float farther) {
    Shaft shaft(0, 200);
    shaft.l.speed = 300;
    for (sh::Vec3f& stop : shaft.g.movers[1].stops) stop.y += farther;
    shaft.g.nodes[1].origin.y += farther;
    shaft.s.origin = {x, y, 24};
    shaft.s.velocity = {0, 0, 0};
    shaft.p.yaw = 90;
    pp::Want w;
    pp::await_transfer(shaft.p, shaft.s, shaft.l, 0, 1, 13, w);
    return w;
  };
  const pp::Want run = keys(200, -32, 60), side = keys(200, 40, 0);
  CHECK(run.forward == 0 && run.side == 0);
  CHECK(keys(200, 20, 60).forward < 0);  // back from the lip
  CHECK(keys(160, -32, 60).side > 0);    // onto the leap's line, the view kept across
  CHECK(side.forward == 0 && side.side == 0);
  CHECK(keys(200, -32, 0).forward > 0);  // up to the gap
  CHECK(keys(500, -32, 0).side == 0);    // on no platform of his: his own business
}

TEST(a_platform_that_stands_a_second_is_hopped_onto_as_it_comes_to_its_stop) {
  // hangar2's loaders: there for a second, less than the steps and the leap take.
  const auto hops = [](float stood_s) {
    Shaft shaft(stood_s);
    shaft.g.movers[1].stop_wait_s = {1, 1};
    pp::Want w;
    return shaft.hops(w) && w.jump;
  };
  CHECK(hops(0.2f));
  CHECK(!hops(0.7f));  // gone before he is down
}

// hangar2's platform over the cellar, on its way toward the ledge with the button: he jumped from
// its middle as it came in, and fell short. From its rim, once it has stopped or turned.
TEST(a_standing_jump_off_a_platform_is_made_from_its_rim_once_it_stops_coming_nearer) {
  Shaft at(1);
  sb::Pilot& p = at.p;
  p.route = {0, 1};
  p.k = 0;
  p.yaw = 0;
  const auto jumps = [&](float x, float speed, double moved_ago) {
    sb::Pilot q = p;
    q.movers_seen[0].vel = {speed, 0, 0};
    q.movers_seen[0].at_s = q.clock_s - moved_ago;
    at.s.origin = {x, 0, 24};
    at.s.velocity = {};
    pp::Want w;
    sh::Vec3f target;
    const char* why = "";
    const bool now = pp::approach_jump(q, at.s, at.g.nodes[0].origin, {160, 0, 24}, 0, w, target,
                                       why, false, 14, true);
    CHECK_MSG(now == w.jump, why);
    return now;
  };
  CHECK(!jumps(0, 0, 1));     // from its middle: to the rim first
  CHECK(!jumps(40, 120, 0));  // there, and carried on
  CHECK(jumps(40, 120, 1));   // it stopped
  CHECK(jumps(40, -120, 0));  // it carries him back: now
}
