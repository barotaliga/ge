// The pilot at a floor that sinks when a field is touched, and on a plat that goes up through a
// hole (bot/brain/pilot_movers.hpp): the field is walked into, off the raised floor's top too
// (`to_call_field`); a drop beside the raised floor is not held by it (`falls_beside`); a rider
// under the hole's rim moves on until his head is clear of it (`ride_middle`).
//
// ge:summary Tests for the pilot at a called gate and under the rim of a lift's hole
// ge:keywords test pilot lift gate field touch to_call_field falls_beside ride_middle rim sinks
// ge:skill shooterbots testing
#include "bot/brain/pilot_movers.hpp"
#include "bot/brain/pilot_step_parts.hpp"

#include <vector>

#include "check.hpp"
#include "shooter/brush_hull.hpp"

namespace {

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
namespace pp = sb::pilot_parts;
using sb::Vec3f;

struct Boxes {
  std::vector<sh::Brush> brushes;
  sh::HullData point, clip;
  sh::MoveWorld world;

  void box(Vec3f lo, Vec3f hi) {
    sh::Brush b;
    b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
    brushes.push_back(b);
  }
  void build() {
    point = sh::build_point_hull(brushes);
    clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
    world.solids[0].point_hull = point.hull();
    world.solids[0].clip_hull = clip.hull();
    world.solids[0].mins = {-512, -512, -64};
    world.solids[0].maxs = {512, 512, 512};
    world.count = 1;
  }
};

// e4m4's gate: 110 deep and 160 high across a corridor, sunk level with its floor when the field
// in front of it (toward +y) is touched.
struct Gate {
  sh::BrushModel model{};
  sb::NavGraph g;
  std::vector<sb::NavMover> raised;
  Boxes hall;
  sb::Pilot p;
  sb::PilotSense s;

  Gate() {
    sb::NavMover rest;
    rest.ent = 5;
    rest.model = &model;
    rest.absmin = {-180, -110, -152};
    rest.absmax = {180, 0, 6};
    rest.travel = {0, 0, 154};
    rest.sinks = true;
    rest.call_lo = {-140, 34, 16};
    rest.call_hi = {-126, 160, 30};
    sb::NavMover now = rest;
    now.absmin.z += 154;
    now.absmax.z += 154;
    raised = {now};
    g.movers = {rest};
    g.nodes.resize(3);
    g.nodes[0].origin = {-40, -8, 184};   // on its top, up
    g.nodes[1].origin = {-40, -150, 24};  // behind it
    g.nodes[2].origin = {-40, -60, 24};   // where it stands
    hall.box({-512, -512, -64}, {512, 512, 0});
    hall.build();
    p.g = &g;
    p.set.lip_walk = 1;
    s.world = &hall.world;
    s.movers = raised;
    s.onground = true;
  }
};

TEST(a_gate_a_field_calls_down_is_called_from_before_it_and_from_its_top) {
  Gate d;
  pp::Want w;
  d.s.origin = {-20, 90, 24.03125f};
  CHECK(pp::to_call_field(d.p, d.s, 5, w));
  CHECK(w.side * w.side + w.forward * w.forward > 0.9f);
  d.p.yaw = 180;  // straight at it
  CHECK(pp::to_call_field(d.p, d.s, 5, w) && w.forward > 0.9f);
  d.s.origin = {-60, -10, 184};  // on its top: down in front of it
  CHECK(pp::to_call_field(d.p, d.s, 5, w));
  d.s.origin = {-20, 500, 24.03125f};  // too far from it
  CHECK(!pp::to_call_field(d.p, d.s, 5, w));
  d.s.origin = {-20, 90, 24.03125f};
  d.p.set.lip_walk = 0;  // a campaign's alone
  CHECK(!pp::to_call_field(d.p, d.s, 5, w));
}

TEST(no_field_is_walked_to_for_a_gate_that_is_down_or_that_none_calls) {
  Gate d;
  pp::Want w;
  d.s.origin = {-20, 90, 24.03125f};
  const std::vector<sb::NavMover> down = d.g.movers;
  d.s.movers = down;
  CHECK(!pp::to_call_field(d.p, d.s, 5, w));
  d.s.movers = d.raised;
  d.g.movers[0].call_hi = d.g.movers[0].call_lo;
  CHECK(!pp::to_call_field(d.p, d.s, 5, w));
}

TEST(a_drop_down_beside_a_raised_gate_off_its_top_is_not_held_by_it) {
  Gate d;
  d.s.origin = {-40, -8, 184};
  sb::NavLink l;
  l.kind = sb::NavKind::drop;
  l.mover = 5;
  CHECK(!pp::mover_in_way(d.p, d.s, l, 0, 1));
  CHECK(pp::mover_in_way(d.p, d.s, l, 0, 2));  // through it
  d.p.set.lip_walk = 0;
  CHECK(pp::mover_in_way(d.p, d.s, l, 0, 1));
}

TEST(a_rider_under_the_rim_of_his_lifts_hole_moves_on_until_he_is_clear_of_it) {
  // e1m4's plat, wider than the hole it goes up through: the hole's rim at y -40.
  Boxes shaft;
  shaft.box({-512, -512, -64}, {512, 512, 0});
  shaft.box({-512, -512, 200}, {512, -40, 260});
  shaft.build();
  const sh::BrushModel model{};
  sb::NavMover plat;
  plat.ent = 7;
  plat.model = &model;
  plat.absmin = {-64, -100, -200};
  plat.absmax = {64, 100, 0};
  sb::NavGraph g;
  g.movers = {plat};
  sb::Pilot p;
  p.g = &g;
  p.set.lip_walk = 1;
  const std::vector<sb::NavMover> movers = {plat};
  sb::PilotSense s;
  s.world = &shaft.world;
  s.movers = movers;
  s.onground = true;
  const Vec3f top{48, -20, 284};
  Vec3f spot = top;
  s.origin = {48, -31, 24.03125f};  // near enough the spot, his box under the rim
  CHECK(pp::ride_middle(p, s, 7, true, top, spot) < 11);
  s.origin.y = -20;  // clear of it
  CHECK(pp::ride_middle(p, s, 7, true, top, spot) == p.set.arrive);
  s.origin.y = -31;
  p.set.lip_walk = 0;
  CHECK(pp::ride_middle(p, s, 7, true, top, spot) == p.set.arrive);
}

TEST(under_a_raised_lift_shut_to_him_his_plan_starts_past_the_floor_it_sweeps) {
  // bunk1's: he backed off a fight into the far corner of its shaft, and the floor just outside is
  // led off by the lift's own ways alone.
  Boxes hall;
  hall.box({-512, -512, -40}, {512, 512, 0});
  hall.build();
  const sh::BrushModel model{};
  sb::NavMover rest;
  rest.ent = 7;
  rest.model = &model;
  rest.absmin = {-64, -64, -200};
  rest.absmax = {64, 64, 0};
  sb::NavMover up = rest;
  up.absmin.z = 0;
  up.absmax.z = 200;
  sb::NavGraph g;
  g.nodes.resize(4);
  g.nodes[0].origin = {-40, 0, 24};  // under it
  g.nodes[1].origin = {64, 0, 24};   // just outside: on only through it
  g.nodes[2].origin = {96, 0, 24};
  g.nodes[3].origin = {128, 0, 24};
  g.nodes[0].mover = 7;
  g.links = {
      {.to = 1, .mover = 7}, {.to = 2, .mover = 7}, {.to = 3, .mover = -1}, {.to = 2, .mover = -1}};
  for (int32_t k = 0; k < 4; k++) {
    g.nodes[static_cast<size_t>(k)].links = 1;
    g.nodes[static_cast<size_t>(k)].first_link = k;
  }
  g.set.spacing = 1024;
  g.lo = {-512, -512, 0};
  g.cols = g.rows = 1;
  g.col_first = {0};
  g.col_n = {4};
  g.movers = {rest};
  sb::Pilot p;
  p.g = &g;
  p.set.lip_walk = 1;
  const std::vector<sb::NavMover> movers = {up};
  sb::PilotSense s;
  s.world = &hall.world;
  s.movers = movers;
  s.onground = true;
  s.origin = {-48, 0, 24};
  CHECK(pp::plan_from(p, s) == 1);
  p.barred[0] = 7;
  CHECK(pp::plan_from(p, s) == 2);
}

}  // namespace
