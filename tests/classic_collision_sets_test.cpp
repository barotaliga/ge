// EVERY GAME'S BODY OVER EVERY GAME'S COLLISION SET. One course of brushes, three bodies (Quake's,
// Quake II's, Quake III Arena's player moves) and three collision sets (shooter/collision.hpp).
// A set is known by what it does in three places, whatever body runs it:
//
//                                             Quake   Quake II   Quake III Arena
//   an eighth over the floor: on the ground    yes      yes         yes
//   half a unit over the floor: on the ground  yes      no          no      (it looks 1 / 0.25
//   under) rising 12 over the floor into a ledge 28   stops    climbs      climbs  (the air steps)
//   rising 24 over the floor into a ledge 40   stops    climbs      stops   (only off near ground)
//
// So each pairing's test runs the body through the three places over the other game's set and
// expects that set's row. The sets on their own are held to their numbers beside it: how much of
// a velocity into a wall is left, the steep plane kept, the stop a set's trace rules make.
//
// ge:summary Tests: each classic game's body over each game's collision set, and the sets' numbers
// ge:keywords test collision-set pairing cr_physics ground-reach air-step overbounce steep
// ge:keywords trace-rules margin remix q1 q2 q3
// ge:skill classic shooter testing
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooter/body_boxes.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/collision_sets.hpp"
#include "shooter/pmove.hpp"
#include "shooter/slide.hpp"
#include "shooter/world.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_move_scenarios.hpp"

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sh = ge::shooter;
using sh::CollisionSet;
using sh::Vec3f;

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  return br::box_brush(lo, hi, sh::kSqSolid, "world/wall");
}

// The course: a floor at 0; from x 100 on a ledge 28 high where y is under 0 and one 40 high where
// y is over 0; a wall at x 400; a ramp too steep to stand on (2 up for 1 along +y) from y 600.
constexpr float kLedge = 100, kWall = 400;
constexpr float kNearY = -128, kFarY = 128;
constexpr float kFloor[6] = {-1024, -1024, -16, 1024, 1024, 0};
constexpr float kNearLedge[6] = {kLedge, -256, 0, 300, 0, 28};
constexpr float kFarLedge[6] = {kLedge, 0, 0, 300, 256, 40};
constexpr float kWallBox[6] = {kWall, -1024, 0, 416, 1024, 512};

sh::Brush hull_box(const float* b) {
  sh::Brush out;
  out.planes = {{{1, 0, 0}, b[3]},   {{-1, 0, 0}, -b[0]}, {{0, 1, 0}, b[4]},
                {{0, -1, 0}, -b[1]}, {{0, 0, 1}, b[5]},   {{0, 0, -1}, -b[2]}};
  return out;
}

struct Course {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  sh::MoveWorld q1;  // the brushes, as Quake's move meets a map of them
  sh::HullData point, clip;
  sh::MoveWorld q1_hulls;  // the same boxes as clip hulls, as it meets a map of its own
  gc::Q2BrushWorld q2;
  gc::Q3BrushWorld q3;

  Course() {
    br::BrushWorld w;
    w.models.resize(1);
    auto& m = w.models[0];
    for (const float* b : {kFloor, kNearLedge, kFarLedge, kWallBox})
      m.push_back(box(b[0], b[1], b[2], b[3], b[4], b[5]));
    br::WorldBrush ramp = box(-128, 600, 0, 128, 856, 256);
    const float up[3] = {0, -2, 1};
    br::add_side(&ramp, up, -1200.0f / 2.2360679f);
    m.push_back(ramp);
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
    CHECK_MSG(br::read_bsp(bytes, &map, &error), error);
    tracer = std::make_unique<br::BrushTracer>(map);
    q1.solids[0] = sh::brushes_solid(*tracer, 0, {}, {-1024, -1024, -16}, {1024, 1024, 512});
    q1.count = 1;
    q2.tracer = tracer.get();
    q3.tracer = tracer.get();
    std::vector<sh::Brush> boxes;
    for (const float* b : {kFloor, kNearLedge, kFarLedge, kWallBox}) boxes.push_back(hull_box(b));
    point = sh::build_point_hull(boxes);
    clip = sh::build_box_hull(boxes, sh::kPlayerMins, sh::kPlayerMaxs);
    q1_hulls.solids[0].point_hull = point.hull();
    q1_hulls.solids[0].clip_hull = clip.hull();
    q1_hulls.count = 1;
  }
};

// What one command left: where the box is and whether its body says it stands on something.
struct After {
  Vec3f origin;
  bool grounded = false;
};

After quake_body(Course& c, const CollisionSet* set, Vec3f origin, Vec3f velocity, int msec) {
  sh::MoveState s;
  s.origin = origin;
  s.velocity = velocity;
  sh::MoveSettings settings;
  settings.collision = set;
  sh::MoveCmd cmd;
  cmd.msec = static_cast<uint8_t>(msec);
  sh::player_move(s, cmd, settings, c.q1);
  return {s.origin, s.ground != -1};
}

// The same body on a map of its own kind: clip hulls, which have one way to trace.
After quake_body_on_hulls(Course& c, const CollisionSet* set, Vec3f origin, Vec3f velocity,
                          int msec) {
  sh::MoveState s;
  s.origin = origin;
  s.velocity = velocity;
  sh::MoveSettings settings;
  settings.collision = set;
  sh::MoveCmd cmd;
  cmd.msec = static_cast<uint8_t>(msec);
  sh::player_move(s, cmd, settings, c.q1_hulls);
  return {s.origin, s.ground != -1};
}

After quake2_body(Course& c, const CollisionSet* set, Vec3f origin, Vec3f velocity, int msec) {
  gc::Q2Move pm;
  for (int i = 0; i < 3; ++i) {
    pm.s.origin[i] = static_cast<int32_t>(origin[i] * 8);
    pm.s.velocity[i] = static_cast<int32_t>(velocity[i] * 8);
  }
  pm.collision = set;
  pm.cmd.msec = static_cast<uint8_t>(msec);
  gc::q2_move(pm, c.q2.world());
  const Vec3f at{static_cast<float>(pm.s.origin[0]) * 0.125f,
                 static_cast<float>(pm.s.origin[1]) * 0.125f,
                 static_cast<float>(pm.s.origin[2]) * 0.125f};
  return {at, pm.ground_entity != -1};
}

After quake3_body(Course& c, const CollisionSet* set, Vec3f origin, Vec3f velocity, int msec) {
  gc::Q3PlayerState ps = gc::q3_spawn_state(origin);
  ps.velocity[0] = velocity.x;
  ps.velocity[1] = velocity.y;
  ps.velocity[2] = velocity.z;
  gc::Q3Move m;
  m.collision = set;
  m.cmd.server_time = ps.command_time + msec;
  gc::q3_move(ps, m, c.q3.world());
  return {{ps.origin[0], ps.origin[1], ps.origin[2]}, ps.ground_entity != gc::kQ3EntityNone};
}

using Body = After (*)(Course&, const CollisionSet*, Vec3f, Vec3f, int);

// The three places (the table above).
struct Row {
  bool stands_close = false;  // an eighth over the floor: every set's ground
  bool stands_half_over = false;
  bool climbs_near = false;
  bool climbs_far = false;
  bool operator==(const Row&) const = default;
};

Row row_of(std::string_view set_id) {
  if (set_id == "q1") return {true, true, false, false};
  if (set_id == "q2") return {true, false, true, true};
  return {true, false, true, false};
}

// `body` through the three places over `set` (null: the body's own), the course traced by the
// rules that go with the set as a server sets them.
Row run_places(Body body, const CollisionSet* set, const CollisionSet& rules_of) {
  Course c;
  c.tracer->set_rules(rules_of.trace_rules);
  Row r;
  r.stands_close = body(c, set, {0, kNearY, 24.125f}, {}, 8).grounded;
  r.stands_half_over = body(c, set, {0, kNearY, 24.5f}, {}, 8).grounded;
  const Vec3f rising{300, 0, 100};
  r.climbs_near = body(c, set, {kLedge - 18, kNearY, 24 + 12}, rising, 50).origin.x > kLedge - 10;
  r.climbs_far = body(c, set, {kLedge - 18, kFarY, 24 + 24}, rising, 50).origin.x > kLedge - 10;
  return r;
}

void check_pairing(Body body, std::string_view set_id) {
  const CollisionSet& set = *sh::collision_set(set_id);
  const Row got = run_places(body, &set, set);
  const Row want = row_of(set_id);
  CHECK_MSG(got.stands_close == want.stands_close, "an eighth over the floor");
  CHECK_MSG(got.stands_half_over == want.stands_half_over, "half a unit over the floor");
  CHECK_MSG(got.climbs_near == want.climbs_near, "the ledge 28 high from 12 over the floor");
  CHECK_MSG(got.climbs_far == want.climbs_far, "the ledge 40 high from 24 over the floor");
}

// A body's own set, named or left to the body, is one and the same move.
void check_own(Body body, std::string_view set_id) {
  const CollisionSet& set = *sh::collision_set(set_id);
  CHECK(run_places(body, nullptr, set) == row_of(set_id));
  check_pairing(body, set_id);
  Course a, b;
  a.tracer->set_rules(set.trace_rules);
  b.tracer->set_rules(set.trace_rules);
  const Vec3f start{0, kNearY, 60}, velocity{280, 40, 0};
  const After named = body(a, &set, start, velocity, 50);
  const After own = body(b, nullptr, start, velocity, 50);
  CHECK(named.origin == own.origin && named.grounded == own.grounded);
}

// The player's box on the course as a set sees it, with no body round it.
sh::CollideTrace box_sweep(void* ctx, Vec3f start, Vec3f end) {
  const sh::HullTrace t = sh::player_trace(static_cast<Course*>(ctx)->q1, start, end);
  sh::CollideTrace out;
  out.all_solid = t.allsolid;
  out.start_solid = t.startsolid;
  out.fraction = t.fraction;
  out.end = t.endpos;
  out.normal = t.plane.normal;
  out.entity = t.ent;
  return out;
}

struct Box {
  Course course;
  sh::CollideBody body;
  explicit Box(const CollisionSet& set, Vec3f origin, Vec3f velocity = {}) {
    course.tracer->set_rules(set.trace_rules);
    body.ctx = &course;
    body.trace = &box_sweep;
    body.origin = origin;
    body.velocity = velocity;
    body.seconds = 0.2f;
    body.options = set.options;
    body.settle = true;
  }
};

constexpr std::string_view kSets[] = {"q1", "q2", "q3"};

}  // namespace

TEST(the_three_sets_are_found_by_their_games_ids) {
  CHECK(sh::collision_set("q1") == &sh::q1_collision());
  CHECK(sh::collision_set("q2") == &sh::q2_collision());
  CHECK(sh::collision_set("q3") == &sh::q3_collision());
  CHECK(sh::collision_set("q4") == nullptr && sh::collision_by_number(0) == nullptr);
  for (int n = 1; n <= 3; ++n) CHECK(sh::collision_number(sh::collision_by_number(n)) == n);
  CHECK(sh::collision_by_number(3) == &sh::q3_collision() && sh::collision_number(nullptr) == 0);
  for (std::string_view id : kSets) {
    const CollisionSet& set = *sh::collision_set(id);
    CHECK(set.id == id);
    CHECK(set.move != nullptr && set.find_ground != nullptr);
    CHECK(set.step == 18);
  }
  CHECK(sh::q1_collision().reach == 1);
  CHECK(sh::q2_collision().reach == 0.25f && sh::q3_collision().reach == 0.25f);
  CHECK(sh::q2_collision().trace_rules == br::TraceRules::q2);
  CHECK(sh::q3_collision().trace_rules == br::TraceRules::q3);
}

TEST(the_bodies_are_found_by_id_and_number) {
  for (int n = 1; n <= 5; ++n) {
    const ge::shooter::BodyBoxes* b = ge::shooter::body_by_number(n);
    CHECK(b != nullptr && ge::shooter::body_boxes(b->id) == b && ge::shooter::body_number(b) == n);
  }
  CHECK(ge::shooter::body_boxes("") == nullptr && ge::shooter::body_by_number(0) == nullptr);
  CHECK(ge::shooter::body_by_number(6) == nullptr);
  CHECK(ge::shooter::body_by_number(4)->id == "rtcw");
  CHECK(ge::shooter::body_by_number(5)->id == "doom");
  CHECK(ge::shooter::kRtcwBody.top(false, false) == 48 &&
        ge::shooter::kRtcwBody.top(false, true) == 24);
  CHECK(ge::shooter::kQ1Body.top(false, true) == 32);  // Quake's never crouches
  CHECK(ge::shooter::kQ3Body.top(false, true) == 16 && ge::shooter::kQ2Body.top(true, false) == -8);
}

TEST(quakes_body_over_its_own_collision) {
  check_own(&quake_body, "q1");
  CHECK(run_places(&quake_body_on_hulls, nullptr, sh::q1_collision()) == row_of("q1"));
}
TEST(quake2s_body_over_its_own_collision) { check_own(&quake2_body, "q2"); }
TEST(quake3s_body_over_its_own_collision) { check_own(&quake3_body, "q3"); }

TEST(quakes_body_over_quake2s_collision) { check_pairing(&quake_body, "q2"); }
TEST(quakes_body_over_quake3s_collision) { check_pairing(&quake_body, "q3"); }
TEST(quakes_body_on_clip_hulls_over_quake2s_collision) {
  check_pairing(&quake_body_on_hulls, "q2");
}
TEST(quakes_body_on_clip_hulls_over_quake3s_collision) {
  check_pairing(&quake_body_on_hulls, "q3");
}
TEST(quake2s_body_over_quakes_collision) { check_pairing(&quake2_body, "q1"); }
TEST(quake2s_body_over_quake3s_collision) { check_pairing(&quake2_body, "q3"); }
TEST(quake3s_body_over_quakes_collision) { check_pairing(&quake3_body, "q1"); }
TEST(quake3s_body_over_quake2s_collision) { check_pairing(&quake3_body, "q2"); }

// Into a wall at 300 a second: Quake keeps none of it, Quake II leaves the wall at 1% of it,
// Quake III Arena at 0.1%. The speed along the wall is kept by all three.
TEST(what_each_set_leaves_of_a_velocity_into_a_wall) {
  const float left[] = {0, -3, -0.3f};
  for (int i = 0; i < 3; ++i) {
    const CollisionSet& set = *sh::collision_set(kSets[i]);
    Box b(set, {kWall - 50, 500, 200}, {300, 100, 0});
    set.move(b.body, sh::CollideMedium::air, false);
    CHECK_MSG(std::fabs(b.body.velocity.x - left[i]) < 0.01f, std::string(kSets[i]));
    CHECK(std::fabs(b.body.velocity.y - 100) < 0.01f);
    CHECK((b.body.blocked & sh::kCollideWall) != 0);
  }
  Box q1(sh::q1_collision(), {kWall - 50, 500, 200}, {300, 100, 0});
  sh::q1_collision().move(q1.body, sh::CollideMedium::air, false);
  CHECK(q1.body.velocity.x == 0 && q1.body.velocity.y == 100);
}

// Where the box stops against the wall is the trace rules' that go with the set: a thirty-second
// of a unit short of it for Quake and Quake II, an eighth for Quake III Arena.
TEST(each_sets_trace_rules_make_its_stop_before_a_wall) {
  const float margin[] = {0.03125f, 0.03125f, 0.125f};
  for (int i = 0; i < 3; ++i) {
    const CollisionSet& set = *sh::collision_set(kSets[i]);
    Box b(set, {kWall - 50, 500, 200}, {300, 0, 0});
    const sh::CollideTrace t = b.body.sweep(b.body.origin, {kWall, 500, 200});
    CHECK_MSG(std::fabs(t.end.x - (kWall - 16 - margin[i])) < 0.001f, std::string(kSets[i]));
  }
}

// Half a unit over the floor Quake's set finds the ground and sets the player down on it; the
// other two look a quarter under the feet and find the open.
TEST(how_far_under_the_feet_each_set_looks) {
  for (std::string_view id : kSets) {
    const CollisionSet& set = *sh::collision_set(id);
    Box b(set, {0, kNearY, 24.5f});
    set.find_ground(b.body);
    if (id == "q1") {
      CHECK(b.body.found == sh::CollideFound::walk && b.body.ground == sh::CollideGround::walk);
      CHECK(b.body.origin.z < 24.1f);
    } else {
      CHECK(b.body.found == sh::CollideFound::open && b.body.ground == sh::CollideGround::none);
      CHECK(b.body.origin.z == 24.5f);
    }
    // Rising fast, nobody is on the ground: over 180 for Quake and Quake II.
    Box up(set, {0, kNearY, 24.1f}, {0, 0, 200});
    set.find_ground(up.body);
    if (id != "q3") CHECK(up.body.found == sh::CollideFound::thrown);
    CHECK(up.body.ground == sh::CollideGround::none);
  }
}

// On a plane too steep to stand on, Quake III Arena's set keeps the plane (its slide runs along
// it); the other two have no ground at all.
TEST(the_steep_plane_only_quake3s_set_keeps) {
  for (std::string_view id : kSets) {
    const CollisionSet& set = *sh::collision_set(id);
    // The box's low corner is a tenth over the ramp at y 640: z = 2 (y + 16) - 1200 + 24.
    Box b(set, {0, 640, 2 * (640 + 16) - 1200 + 24 + 0.1f});
    set.find_ground(b.body);
    CHECK_MSG(b.body.found == sh::CollideFound::steep, std::string(id));
    CHECK(b.body.ground == (id == "q3" ? sh::CollideGround::steep : sh::CollideGround::none));
  }
}

namespace {

// A world of upright boxes for the step's cases: the box swept against each, grown by the
// player's box, by the slab test; a start inside one is in a solid.
struct Blocks {
  struct Block {
    Vec3f lo, hi;
  };
  std::vector<Block> blocks;
  static sh::CollideTrace sweep(void* ctx, Vec3f start, Vec3f end) {
    const auto& self = *static_cast<const Blocks*>(ctx);
    const Vec3f mins = sh::kPlayerMins, maxs = sh::kPlayerMaxs;
    sh::CollideTrace best;
    best.end = end;
    for (const Block& k : self.blocks) {
      const Vec3f lo{k.lo.x - maxs.x, k.lo.y - maxs.y, k.lo.z - maxs.z};
      const Vec3f hi{k.hi.x - mins.x, k.hi.y - mins.y, k.hi.z - mins.z};
      bool inside = true;
      for (int i = 0; i < 3; ++i) inside = inside && start[i] > lo[i] && start[i] < hi[i];
      if (inside) {
        best.start_solid = best.all_solid = true;
        best.fraction = 0;
        best.end = start;
        return best;
      }
      float enter = 0, leave = 1;
      int axis = -1;
      float sign = 0;
      bool miss = false;
      for (int i = 0; i < 3 && !miss; ++i) {
        const float d = end[i] - start[i];
        if (d == 0) {
          miss = start[i] <= lo[i] || start[i] >= hi[i];
          continue;
        }
        float t0 = (lo[i] - start[i]) / d, t1 = (hi[i] - start[i]) / d;
        float s = -1;
        if (t0 > t1) {
          std::swap(t0, t1);
          s = 1;
        }
        if (t0 > enter) {
          enter = t0;
          axis = i;
          sign = s;
        }
        leave = std::min(leave, t1);
        miss = enter >= leave;
      }
      if (miss || axis < 0 || enter >= best.fraction) continue;
      const float len = length(end - start);
      best.fraction = std::max(0.0f, enter - 0.125f / len);
      best.normal = {};
      best.normal[axis] = sign;
      best.end = start + (end - start) * best.fraction;
      best.entity = 0;
    }
    return best;
  }
};

// The floor at 0, a step 8 high from x 100 on, and a ceiling 10 over the standing box's head
// short of the step. Quake III Arena's own step rises the 10 there is room for and climbs; a set
// told to rise a whole step or not at all finds the raised box in the ceiling and stays below.
sh::CollideBody step_body(Blocks& w, uint32_t options) {
  w.blocks = {{{-512, -512, -16}, {512, 512, 0}},
              {{100, -512, 0}, {512, 512, 8}},
              {{-512, -512, 66}, {90, 512, 128}}};
  sh::CollideBody b;
  b.ctx = &w;
  b.trace = &Blocks::sweep;
  b.origin = {100 - 17, 0, 24.0625f};
  b.velocity = {300, 0, 0};
  b.seconds = 0.1f;
  b.options = options;
  b.settle = true;
  sh::q3_collision().find_ground(b);
  return b;
}

}  // namespace

TEST(a_whole_step_or_none_under_the_full_step_switch) {
  Blocks w;
  sh::CollideBody own = step_body(w, 0);
  CHECK(own.ground == sh::CollideGround::walk);
  sh::q3_collision().move(own, sh::CollideMedium::ground, false);
  CHECK(own.stepped && own.origin.x > 100 - 15 && std::fabs(own.origin.z - 32) < 0.2f);

  sh::CollideBody full = step_body(w, sh::kCollideFullStep);
  sh::q3_collision().move(full, sh::CollideMedium::ground, false);
  CHECK(!full.stepped && full.origin.x < 100 - 15 && full.origin.z == 24.0625f);

  // With the ceiling gone the whole step is taken, up 18 and back down 18 onto the step.
  sh::CollideBody open = step_body(w, sh::kCollideFullStep);
  w.blocks.pop_back();
  sh::q3_collision().move(open, sh::CollideMedium::ground, false);
  CHECK(open.stepped && open.origin.x > 100 - 15 && std::fabs(open.origin.z - 32) < 0.2f);
}

namespace {

// Ground a little under the feet whose rise is exactly the float 0.7 (a hair under 0.7).
sh::CollideTrace hair_under(void*, Vec3f start, Vec3f end) {
  sh::CollideTrace t;
  t.fraction = 0.5f;
  t.end = start + (end - start) * 0.5f;
  t.normal = {0, 0.71414286f, 0.7f};
  t.entity = 0;
  return t;
}

}  // namespace

TEST(the_walkable_compare_in_double_under_the_wide_switch) {
  sh::CollideBody b;
  b.trace = &hair_under;
  b.origin = {0, 0, 24};
  sh::q3_collision().find_ground(b);
  CHECK(b.ground == sh::CollideGround::walk);
  b.options = sh::kCollideWalkWide;
  sh::q3_collision().find_ground(b);
  CHECK(b.ground == sh::CollideGround::steep && b.found == sh::CollideFound::steep);
}

TEST(a_rising_step_off_ground_of_exactly_the_float_rise_does_not_step) {
  // The rising check holds the rise against 0.7 in double whatever the switches: the float 0.7 is
  // a hair under it, so the body does not step up off that ground while it still rises.
  for (uint32_t options : {0u, sh::kCollideWalkWide}) {
    sh::CollideBody b;
    b.trace = &hair_under;
    b.options = options;
    b.origin = {0, 0, 24};
    b.velocity = {0, -200, 100};
    sh::q3_collision().move(b, sh::CollideMedium::ground, false);
    CHECK_MSG(!b.stepped,
              "rising off ground of rise 0.7f: no step; read genres/shooter/collide_q3.cpp "
              "step_slide (skill: shooter)");
  }
}
