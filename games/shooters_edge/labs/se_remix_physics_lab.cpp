// LAB `se-remix-physics`: THE PLAYERS' BODIES UNDER CLASSIC REMIX'S `cr_physics`. Each game's move
// keeps its own body (the step's order, the duck, the timers); `cr_physics` sets another game's
// physics on it (profiles/remix_arsenal.hpp's `kRemixPhysics`): the running speed, friction, the
// air, the landing and the water, and that game's collision set under the body
// (shooter/collision_sets.hpp: its slide, its steps, its ground check, traced by the rules that
// go with it). Three bodies (Quake's, Quake II's, Quake III Arena's) under four physics (theirs
// and Return to Castle Wolfenstein's): twelve pairings, each run through the same scripts by one
// interface (`Body`).
//
// THE RUN: on a flat floor of brushes a scripted player runs forward for a second, then
// strafe-jumps weaving at the move's best angle for four; in a pool it swims forward for two.
// THE STAIR JUMP: the player runs at a ledge 24 or 32 high, jumps short of it and holds the jump,
// so a second jump goes off on the first step on the ledge; the table gives each pairing's best
// height over the ledge.
// THE COLLISION'S PLACES: half a unit over the floor (does the body stand?), rising 12 over the
// floor into a ledge 28 high and 24 over into one 40 high (does it climb?): a collision set is
// known by its answers, whatever body runs it. The three sets' own numbers stand beside them.
// THE BOXES (`cr_player_collision`): each game's rules giving their players each game's standing,
// crouched and dead boxes (shooter/body_boxes.hpp); a gap 31 wide only the narrower box fits
// through, and roofs 44 and 32 high only a crouched box fits under.
// The harm a fall does is the rules' (the classic arena's `sv_falldamage`), held by
// tests/shooters_edge_remix_test.cpp, not here.
//
// What it shows: a chart of the speed over time for each physics (the three bodies wearing it
// should lie on one line), the same for the stair jump, the path of a box met rising at a ledge
// under each set, and the tables. Deterministic: the digest holds the numbers.
//
// ge:summary Lab: three games' bodies under cr_physics: run, strafe-jump, swim, stairs, collision
// ge:keywords lab se-remix-physics cr_physics classic-remix movement-feel strafe-jump bunny-hop
// ge:keywords sv_physics pm_airaccel pm_airwish pm_swimscale run-speed air-gain swim-speed
// ge:keywords stair-jump double-jump pm_collision air-step collision-set pairing q1 q2 q3
// ge:keywords cr_player_collision sv_body body-boxes crouch player-box gap roof
// ge:skill shooter labs
// ge:test tests/shooters_edge_remix_test.cpp
// A build without the games it compares has no such lab (the three games' moves side by side;
// SE_GAMES).
#if SE_BUILT_Q1 && SE_BUILT_Q2 && SE_BUILT_Q3
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "core/libm/libm.hpp"
#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "shooter/body_boxes.hpp"
#include "shooter/collision_sets.hpp"
#include "shooter/pmove.hpp"
#include "shooter/settings.hpp"
#include "shooter/world.hpp"
#include "shooters_edge/games/q1/defs/q1_move.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_move_scenarios.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"

namespace {

namespace gl = ge::lab;
namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace lm = ge::core::libm;
namespace pr = shooters_edge::profiles;
using sh::Vec3f;

constexpr int kMsec = 10;        // a command every 10 ms
constexpr double kRunS = 1;      // running forward
constexpr double kHopS = 4;      // then strafe-jumping
constexpr double kSwimS = 2;     // swimming forward, in the pool
constexpr float kPoolTop = 512;  // the pool's water fills the room to here
constexpr double kPi = 3.14159265358979323846;
// The floor's half width, inside Quake II's packed origins (eighths in 16 bits).
constexpr float kFloorHalf = 4088;

constexpr std::string_view kGames[] = {"q1", "q2", "q3"};
// Whose physics and boxes the three wear.
constexpr std::string_view kWorn[] = {"q1", "q2", "q3", "rtcw"};

// A solid box laid on the floor: a wall beside a gap, or a roof over a passage.
struct Slab {
  float lo[3], hi[3];
};

// The floor, written and read back as a map of brushes.
struct Floor {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  bool ok = false;
  std::string error;

  // `ledge`: a step that high fills the floor's +x half (its edge at x 0): a stair, or a wall.
  // `slabs`: more solid boxes on the floor.
  explicit Floor(bool pool, float ledge = 0, std::span<const Slab> slabs = {}) {
    br::BrushWorld w;
    w.models.resize(1);
    const float lo[3] = {-kFloorHalf, -kFloorHalf, -16}, hi[3] = {kFloorHalf, kFloorHalf, 0};
    w.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
    const float step_lo[3] = {0, -kFloorHalf, 0}, step_hi[3] = {kFloorHalf, kFloorHalf, ledge};
    if (ledge > 0)
      w.models[0].push_back(br::box_brush(step_lo, step_hi, sh::kSqSolid, "world/floor"));
    // A ceiling far above, so the air between is inside the map (outside its bounds is solid).
    const float top_lo[3] = {-kFloorHalf, -kFloorHalf, 1024},
                top_hi[3] = {kFloorHalf, kFloorHalf, 1040};
    w.models[0].push_back(br::box_brush(top_lo, top_hi, sh::kSqSolid, "world/floor"));
    const float water_lo[3] = {-kFloorHalf, -kFloorHalf, 0},
                water_hi[3] = {kFloorHalf, kFloorHalf, kPoolTop};
    if (pool) w.models[0].push_back(br::box_brush(water_lo, water_hi, sh::kSqWater, "world/water"));
    for (const Slab& slab : slabs)
      w.models[0].push_back(br::box_brush(slab.lo, slab.hi, sh::kSqSolid, "world/floor"));
    std::vector<uint8_t> bytes;
    ok = br::write_brush_world(w, &bytes, &error) && br::read_bsp(bytes, &map, &error);
    if (ok) tracer = std::make_unique<br::BrushTracer>(map);
  }

  sh::MoveWorld solids() const {
    sh::MoveWorld world;
    world.solids[0] = sh::brushes_solid(*tracer, 0, {0, 0, 0}, {-kFloorHalf, -kFloorHalf, -16},
                                        {kFloorHalf, kFloorHalf, 1040});
    world.count = 1;
    return world;
  }
};

// What the hands hold for one command: the view's yaw (degrees), the forward and side keys
// (-1, 0 or 1), the jump and the crouch (down on the up axis).
struct Hands {
  double yaw = 0;
  int forward = 0, side = 0;
  bool jump = false, crouch = false;
};

// ONE GAME'S BODY, WEARING A PHYSICS: placed, stepped a command at a time and read, whichever
// game's move it is. `wish`, `cap` and `accel` are the air's numbers the strafing script steers
// by: the wish speed of a held key, the speed the gain is measured against (0: the wish) and the
// acceleration.
struct Body {
  double wish = 320, cap = 0, accel = 1;
  virtual ~Body() = default;
  virtual void place(Vec3f origin, Vec3f velocity) = 0;
  virtual void step(const Hands& h, int msec) = 0;
  virtual Vec3f origin() const = 0;
  virtual Vec3f velocity() const = 0;
  virtual bool grounded() const = 0;
};

// Quake's: the classic move, its settings set by the server lines a physics is.
struct Q1Body : Body {
  sh::ServerSettings set;
  sh::MoveWorld world;
  sh::MoveState s;

  // `body`: the boxes `cr_player_collision` hands the players (the server line `sv_body`), run by
  // Quake's own move (the one that crouches a body); null: the rules' own box.
  Q1Body(const Floor& f, std::span<const std::string_view> lines, const sh::BodyBoxes* body,
         std::string& error)
      : world(f.solids()) {
    for (const std::string_view line : lines) {
      if (line.starts_with("set ")) continue;  // the rules' own (sv_falldamage)
      const size_t sp = line.find(' ');
      if (!sh::set_setting(set, line.substr(0, sp), line.substr(sp + 1), error)) return;
    }
    if (body != nullptr) {
      set.move.body = body;
      ge::classic::q1_plays(set.move);
    }
    wish = std::min(400.0, double(set.move.maxspeed));
    cap = set.move.air_wish_cap;
    accel = set.move.air_accel != 0 ? set.move.air_accel : set.move.accelerate;
  }
  void place(Vec3f origin, Vec3f velocity) override {
    s = {};
    s.origin = origin;
    s.velocity = velocity;
    s.maxspeed = set.move.maxspeed;
  }
  void step(const Hands& h, int msec) override {
    sh::MoveCmd c;
    c.msec = static_cast<uint8_t>(msec);
    c.angles = {0, float(h.yaw), 0};
    c.forward = int16_t(400 * h.forward);
    c.side = int16_t(400 * h.side);
    c.buttons = h.jump ? sh::kButtonJump : 0;
    c.up = int16_t(h.crouch ? -400 : 0);
    sh::player_move(s, c, set.move, world);
  }
  Vec3f origin() const override { return s.origin; }
  Vec3f velocity() const override { return s.velocity; }
  bool grounded() const override { return s.ground >= 0; }
};

// Quake II's: its move with a feel on it (its own, or another game's).
struct Q2Body : Body {
  gc::Q2BrushWorld brushes;
  pr::MoveFeel feel;
  gc::Q2Move pm;

  Q2Body(const Floor& f, const pr::MoveFeel& worn, const sh::BodyBoxes* body) : feel(worn) {
    brushes.tracer = f.tracer.get();
    if (body != nullptr) feel.body = static_cast<uint8_t>(sh::body_number(body));
    wish = std::min(400.0, double(feel.max_speed));
    // The body's air: the strafing rule at 10 with an air acceleration set, else 1 by the whole
    // wish.
    cap = feel.air_accelerate != 0 ? 30 : 0;
    accel = feel.air_accelerate != 0 ? 10 : 1;
  }
  void place(Vec3f origin, Vec3f velocity) override {
    pm = {};
    for (int k = 0; k < 3; ++k) {
      pm.s.origin[k] = static_cast<int32_t>(origin[k] * 8);
      pm.s.velocity[k] = static_cast<int32_t>(velocity[k] * 8);
    }
    gc::q2_feel(pm, feel);
    pm.changed = velocity.x == 0 && velocity.y == 0 && velocity.z == 0;  // a spawn finds its place
  }
  void step(const Hands& h, int msec) override {
    gc::Q2Cmd c;
    c.msec = static_cast<uint8_t>(msec);
    c.angles[1] = int16_t(int(std::floor(h.yaw * 65536 / 360 + 0.5)) & 0xffff);
    c.forward = int16_t(400 * h.forward);
    c.side = int16_t(400 * h.side);
    c.up = h.jump ? gc::kSqJumpUp : h.crouch ? int16_t(-gc::kSqJumpUp) : 0;
    pm.cmd = c;
    gc::q2_move(pm, brushes.world());
    pm.changed = false;
  }
  Vec3f origin() const override {
    return {float(pm.s.origin[0]) * 0.125f, float(pm.s.origin[1]) * 0.125f,
            float(pm.s.origin[2]) * 0.125f};
  }
  Vec3f velocity() const override {
    return {float(pm.s.velocity[0]) * 0.125f, float(pm.s.velocity[1]) * 0.125f,
            float(pm.s.velocity[2]) * 0.125f};
  }
  bool grounded() const override { return pm.ground_entity >= 0; }
};

// Quake III Arena's: its move with a physics on it (null: its own).
struct Q3Body : Body {
  gc::Q3BrushWorld brushes;
  const pr::Q3Physics* worn;
  const sh::BodyBoxes* body;
  gc::Q3PlayerState ps{};

  Q3Body(const Floor& f, const pr::Q3Physics* physics, const sh::BodyBoxes* boxes)
      : worn(physics), body(boxes) {
    brushes.tracer = f.tracer.get();
    const gc::Q3Feel feel = worn != nullptr ? worn->feel : gc::Q3Feel{};
    wish = worn != nullptr ? worn->speed : 320;
    cap = feel.air_wish_cap;
    accel = feel.air_accelerate;
  }
  void place(Vec3f origin, Vec3f velocity) override {
    ps = gc::q3_spawn_state(origin);
    if (worn != nullptr) ps.speed = worn->speed;
    for (int k = 0; k < 3; ++k) ps.velocity[k] = velocity[k];
  }
  void step(const Hands& h, int msec) override {
    gc::Q3Move m;
    if (worn != nullptr) {
      m.feel = worn->feel;
      m.collision = sh::collision_by_number(worn->collision);
    }
    m.body = body;
    m.cmd.server_time = ps.command_time + msec;
    m.cmd.angles[1] = int(std::floor(h.yaw * 65536 / 360 + 0.5)) & 0xffff;
    m.cmd.forward_move = int8_t(127 * h.forward);
    m.cmd.right_move = int8_t(127 * h.side);
    m.cmd.up_move = h.jump ? int8_t{127} : h.crouch ? int8_t{-127} : int8_t{0};
    gc::q3_move(ps, m, brushes.world());
  }
  Vec3f origin() const override { return {ps.origin[0], ps.origin[1], ps.origin[2]}; }
  Vec3f velocity() const override { return {ps.velocity[0], ps.velocity[1], ps.velocity[2]}; }
  bool grounded() const override { return ps.ground_entity != gc::kQ3EntityNone; }
};

// The collision set a pairing plays: the worn physics' own (Return to Castle Wolfenstein's is its
// generation's, Quake III Arena's).
const sh::CollisionSet& set_of(std::string_view physics) {
  return *sh::collision_set(physics == "rtcw" ? "q3" : physics);
}

// `body`'s game on `f` wearing `physics`, the floor traced by the rules that go with the set
// played, as a server sets them when the map starts. `boxes`: the boxes the players take
// (`cr_player_collision`); null: the rules' own.
std::unique_ptr<Body> make_body(Floor& f, std::string_view body, std::string_view physics,
                                std::string& error, const sh::BodyBoxes* boxes = nullptr) {
  f.tracer->set_rules(set_of(physics).trace_rules);
  if (body == "q1") {
    const pr::RemixPhysics* worn = pr::remix_physics("q1", physics);
    return std::make_unique<Q1Body>(
        f, worn != nullptr ? worn->lines : std::span<const std::string_view>(), boxes, error);
  }
  if (body == "q2") {
    const pr::MoveFeel* worn = pr::q2_feel_as(physics);
    return std::make_unique<Q2Body>(f, worn != nullptr ? *worn : pr::MoveFeel{}, boxes);
  }
  return std::make_unique<Q3Body>(f, pr::q3_physics_as(physics), boxes);
}

std::string label_of(std::string_view body, std::string_view physics) {
  std::string out(pr::physics_game(body));
  if (body != physics) out += ", cr_physics " + std::string(physics);
  return out;
}

// The best angle between the velocity and the wish for the most speed after one command: the
// gain is measured against `cap` (the wish itself when 0), the amount `accel` x the wish x dt.
double best_angle(double speed, double wish, double cap, double accel) {
  const double c = cap > 0 && cap < wish ? cap : wish;
  const double a = accel * wish * kMsec * 0.001;
  if (speed <= 0 || speed <= c - a) return 0;
  const double cosine = std::clamp((c - a) / speed, -1.0, 1.0);
  return lm::acos(cosine) * 180 / kPi;
}

struct Run {
  std::string label;
  std::vector<double> t, value;  // a chart's x and y
  double run_speed = 0, final_speed = 0, top = 0, swim_speed = 0;
};

double flat_speed(const Body& b) {
  const Vec3f v = b.velocity();
  return std::sqrt(double(v.x) * v.x + double(v.y) * v.y);
}

// THE RUN: forward along +x for kRunS, then the side key alone, the view turned so the wish sits
// at the best angle off the velocity, jumping on every landing and changing sides with each jump
// (the weave), so the path keeps near its line.
void run_and_hop(Body& b, Run& r) {
  b.place({0, 0, 24.5f}, {});
  bool jumped = false;
  int side = 0;
  for (int i = 0; i * kMsec * 0.001 < kRunS + kHopS; ++i) {
    const double t = i * kMsec * 0.001;
    Hands h;
    if (t < kRunS) {
      h.forward = 1;
    } else {
      h.jump = b.grounded() && !jumped;
      if (side == 0 || h.jump) side = side > 0 ? -1 : 1;
      h.side = side;
      const Vec3f v = b.velocity();
      const double heading = lm::atan2(v.y, v.x) * 180 / kPi;
      // The side key's wish lies at the view's yaw less 90 x side; it wants the heading less
      // side x the best angle.
      h.yaw = heading - side * best_angle(flat_speed(b), b.wish, b.cap, b.accel) + 90 * side;
    }
    jumped = h.jump;
    b.step(h, kMsec);
    const double v = flat_speed(b);
    r.t.push_back(t);
    r.value.push_back(v);
    if (t < kRunS) r.run_speed = v;
    r.final_speed = v;
    r.top = std::max(r.top, v);
  }
}

// Swimming forward in the pool: the speed it settles at.
double swim(Body& b) {
  b.place({0, 0, kPoolTop / 2}, {});
  Hands h;
  h.forward = 1;
  for (int i = 0; i * kMsec * 0.001 < kSwimS; ++i) b.step(h, kMsec);
  return flat_speed(b);
}

// THE STAIR JUMP: running at +x toward a ledge `ledge` high, the player jumps `before` units short
// of its edge, lets go a step, then holds the jump, so a second jump goes off on the first step on
// the ledge. Returns how high the feet rose over the ledge (the higher of the two jumps' tops), so
// a move that adds the jump to the rise it still carries (a double jump) shows it. `twice` false:
// the one jump alone. The run-up is short and starts where `before` puts it, so a scan of
// `before` in steps finer than a command's travel meets the ledge at every part of a command: a
// set that finds ground under feet still rising does so only where a command ends just over the
// lip, which a run-up from one fixed place never samples.
constexpr int kLead = 12;           // commands of run before the take-off point, to settle
constexpr float kReachBack = 170;   // the farthest take-off whose one jump still comes down on it
constexpr float kStairTie = 1;      // take-offs this near the best are as good as it
constexpr double kStairAlike = 10;  // best second jumps this near one another are one stair jump
constexpr int kStairSteps = kLead + 100;  // the run-up and a second after the jump

float stair(Body& b, float run, float ledge, float before, bool twice, Run* trace = nullptr) {
  b.place({-before - 16 - run * kLead * kMsec * 0.001f, 0, 24.5f}, {run, 0, 0});
  int jumped_at = -1;
  float top = 0;
  for (int i = 0; i < kStairSteps; ++i) {
    Hands h;
    h.forward = 1;
    if (jumped_at < 0 && b.grounded() && b.origin().x + 16 >= -before) jumped_at = i;
    h.jump = i == jumped_at || (twice && jumped_at >= 0 && i > jumped_at + 1);
    b.step(h, kMsec);
    if (jumped_at >= 0) top = std::max(top, b.origin().z - 24 - ledge);
    if (trace != nullptr && jumped_at >= 0 && i - jumped_at <= 90) {
      trace->t.push_back((i - jumped_at) * kMsec * 0.001);
      trace->value.push_back(b.origin().z - 24);
    }
  }
  return top;
}

// THE COLLISION'S PLACES, one command each.
constexpr Vec3f kRising{300, 0, 100};
bool stands_half_over(Body& b) {
  b.place({-200, 0, 24.5f}, {});
  b.step({}, 8);
  return b.grounded();
}
// Rising `over` the floor, 2 short of a ledge's face: across it after 50 ms, or stopped.
bool climbs(Body& b, float over) {
  b.place({-18, 0, 24 + over}, kRising);
  b.step({}, 50);
  return b.origin().x > -10;
}

// The player's box swept through the floor's brushes, with no body round it.
sh::CollideTrace box_sweep(void* ctx, Vec3f start, Vec3f end) {
  const sh::HullTrace t = sh::player_trace(*static_cast<const sh::MoveWorld*>(ctx), start, end);
  sh::CollideTrace out;
  out.all_solid = t.allsolid;
  out.start_solid = t.startsolid;
  out.fraction = t.fraction;
  out.end = t.endpos;
  out.normal = t.plane.normal;
  out.entity = t.ent;
  return out;
}

std::string yes_no(bool b) { return b ? "yes" : "no"; }
std::string fixed(double v, int digits) { return ge::core::num::to_fixed(v, digits); }

// The three sets' own numbers, off a box with no body: how far under the feet a set looks, where
// its trace rules stop the box before a wall, what it leaves of 300 into the wall.
void sets_table(gl::Lab& lab) {
  gl::LabTable table{"THE THREE COLLISION SETS",
                     {"set", "looks under the feet (u)", "steps up (u)", "stops before a wall (u)",
                      "left of 300 into a wall (u/s)", "climbs a step in the air"},
                     {}};
  Floor wall(false, 512);
  if (!wall.ok) return;
  for (const std::string_view id : kGames) {
    const sh::CollisionSet& set = set_of(id);
    wall.tracer->set_rules(set.trace_rules);
    sh::MoveWorld world = wall.solids();
    sh::CollideBody b;
    b.ctx = &world;
    b.trace = &box_sweep;
    b.origin = {-50, 0, 200};
    b.velocity = {300, 100, 0};
    b.seconds = 0.2f;
    b.options = set.options;
    b.settle = true;
    const sh::CollideTrace hit = b.sweep(b.origin, {0, 0, 200});
    const float margin = -16 - hit.end.x;
    set.move(b, sh::CollideMedium::air, false);
    lab.metric(std::string(id) + ".set.margin", margin, "u");
    lab.metric(std::string(id) + ".set.kept", b.velocity.x, "u/s");
    table.rows.push_back({std::string(pr::physics_game(id)), fixed(set.reach, 2),
                          fixed(set.step, 0), fixed(margin, 5), fixed(b.velocity.x, 1),
                          id == "q1"   ? "no"
                          : id == "q2" ? "yes"
                                       : "near the ground"});
  }
  lab.table(table);
}

// THE BOXES (`cr_player_collision`): each game's rules handing their players each game's boxes.
// Return to Castle Wolfenstein's is the widest (36) and tallest (72, 48 crouched). Through a gap 31
// wide only Quake III Arena's box (30 across) fits; under a roof 44 high only a crouched box fits
// (Quake II's 28 tall, Quake III Arena's 40), and under one 32 high only Quake
// II's. Quake's box never crouches. Each run starts 60 short of the slabs and holds the keys for
// four seconds; it passed when the box came out the far side.
constexpr float kGap = 31, kRoofHigh = 44, kRoofLow = 32;
constexpr float kSlabFar = 64;  // the slabs run from x 0 to here
constexpr double kPassS = 4;

bool passes(Body& b, bool crouch) {
  b.place({-60, 0, 24.5f}, {});
  Hands h;
  h.forward = 1;
  h.crouch = crouch;
  for (int i = 0; i * kMsec * 0.001 < kPassS; ++i) b.step(h, kMsec);
  return b.origin().x > kSlabFar + 20;
}

// Each game's three boxes from the side, one panel apart: the standing box's outline, the crouched
// box's and the dead box's, so the gap and the roofs above read against them.
void boxes_shot(gl::Lab& lab) {
  if (!lab.wants("boxes")) return;
  gl::LineChart c;
  c.spikes = false;
  c.frame = {"THE PLAYERS' BOXES BY GAME",
             "standing, crouched and dead, from the side; panels 80 apart",
             "across (units)",
             "height over the feet (units)",
             960,
             420};
  const sh::BodyBoxes* bodies[] = {&sh::kQ1Body, &sh::kQ2Body, &sh::kQ3Body, &sh::kRtcwBody};
  for (int n = 0; n < 4; ++n) {
    const sh::BodyBoxes& b = *bodies[n];
    const double x0 = n * 80.0;
    const auto outline = [&](const char* what, float top) {
      const double l = x0 - b.half, r = x0 + b.half, t = top - b.bottom;
      c.traces.push_back(
          {std::string(pr::physics_game(b.id)) + ", " + what, {l, r, r, l, l}, {0, 0, t, t, 0}});
    };
    outline("standing", b.stand_top);
    if (b.crouches) outline("crouched", b.crouch_top);
    if (b.dead_top != b.stand_top) outline("dead", b.dead_top);
  }
  c.rules = {kRoofLow, kRoofHigh};
  const gl::Chart ch = gl::line_chart(c);
  lab.shot(
      {"boxes",
       ch.title,
       "Each game's player boxes as the rules hand them under cr_player_collision: the standing "
       "box, the crouched box (Quake has none) and the "
       "dead box (Quake's is the standing one). The dashed lines are the roofs of the box "
       "run: 32 and 44 over the floor.",
       "Quake III Arena's box is two units narrower and Return to Castle Wolfenstein's four wider "
       "and the tallest; only Quake II's and Quake III Arena's crouched fit under 44, only "
       "Quake II's under 32",
       {}},
      gl::to_picture(ch.plot));
}

void boxes_table(gl::Lab& lab, std::string& error) {
  const float far_wall = kFloorHalf - 8;
  const Slab gap[] = {{{0, kGap / 2, 0}, {kSlabFar, far_wall, 1024}},
                      {{0, -far_wall, 0}, {kSlabFar, -kGap / 2, 1024}}};
  const Slab high[] = {{{0, -far_wall, kRoofHigh}, {kSlabFar, far_wall, 1024}}};
  const Slab low[] = {{{0, -far_wall, kRoofLow}, {kSlabFar, far_wall, 1024}}};
  Floor gap_floor(false, 0, gap), high_floor(false, 0, high), low_floor(false, 0, low);
  if (!gap_floor.ok || !high_floor.ok || !low_floor.ok) {
    lab.fail("se-remix-physics: the gap or a roof did not build: " + gap_floor.error +
                 high_floor.error + low_floor.error,
             "Read the brush writer's reason above. Skill: bsp.");
    return;
  }
  gl::LabTable table{"THE BOXES UNDER CR_PLAYER_COLLISION",
                     {"rules", "boxes", "through a gap 31 wide", "standing under a roof 44 high",
                      "crouched under a roof 44 high", "crouched under a roof 32 high"},
                     {}};
  for (const std::string_view rules : kGames)
    for (const std::string_view body : kWorn) {
      const sh::BodyBoxes* boxes = sh::body_boxes(body);
      const auto fresh = [&](Floor& f) { return make_body(f, rules, rules, error, boxes); };
      const bool through = passes(*fresh(gap_floor), false);
      const bool standing = passes(*fresh(high_floor), false);
      const bool crouched_high = passes(*fresh(high_floor), true);
      const bool crouched_low = passes(*fresh(low_floor), true);
      const std::string key = "box." + std::string(rules) + "." + std::string(body);
      lab.metric(
          key,
          (through ? 1 : 0) + (standing ? 2 : 0) + (crouched_high ? 4 : 0) + (crouched_low ? 8 : 0),
          "bits");
      table.rows.push_back({std::string(pr::physics_game(rules)),
                            std::string(pr::physics_game(body)) + "'s", yes_no(through),
                            yes_no(standing), yes_no(crouched_high), yes_no(crouched_low)});
    }
  lab.table(table);
  boxes_shot(lab);
}

void run(gl::Lab& lab) {
  Floor floor(false), pool(true), near_ledge(false, 28), far_ledge(false, 40);
  if (!floor.ok || !pool.ok || !near_ledge.ok || !far_ledge.ok) {
    lab.fail("se-remix-physics: the floor, the pool or a ledge did not build: " + floor.error +
                 pool.error + near_ledge.error + far_ledge.error,
             "Read the brush writer's reason above. Skill: bsp.");
    return;
  }
  // The twelve pairings, by physics then body, so the three that should move alike are neighbours.
  struct Pairing {
    std::string_view body, physics;
    std::string label, key;
    Run run, climb;
  };
  std::vector<Pairing> pairings;
  for (const std::string_view physics : kWorn)
    for (const std::string_view body : kGames)
      pairings.push_back({body,
                          physics,
                          label_of(body, physics),
                          std::string(body) + "." + std::string(physics),
                          {},
                          {}});
  std::string error;
  const auto fresh = [&](Floor& f, const Pairing& p) {
    return make_body(f, p.body, p.physics, error);
  };

  gl::LabTable table{"THE BODIES UNDER CR_PHYSICS",
                     {"physics", "body", "running (u/s)", "after 4 s of hops (u/s)", "most (u/s)",
                      "swimming (u/s)"},
                     {}};
  for (Pairing& p : pairings) {
    p.run.label = p.label;
    run_and_hop(*fresh(floor, p), p.run);
    p.run.swim_speed = swim(*fresh(pool, p));
    if (!error.empty()) {
      lab.fail("se-remix-physics: a server line of cr_physics " + std::string(p.physics) +
                   " on Quake's rules was refused: " + error,
               "Fix the line in profiles/remix_arsenal.hpp's kRemixPhysics rows. Skill: shooter.");
      return;
    }
    lab.metric(p.key + ".run", p.run.run_speed, "u/s");
    lab.metric(p.key + ".hops", p.run.final_speed, "u/s");
    lab.metric(p.key + ".swim", p.run.swim_speed, "u/s");
    table.rows.push_back({std::string(pr::physics_game(p.physics)), p.label,
                          fixed(p.run.run_speed, 0), fixed(p.run.final_speed, 0),
                          fixed(p.run.top, 0), fixed(p.run.swim_speed, 0)});
  }
  lab.table(table);

  // The stair jump over ledges 24 and 32 high (above a step, so climbed only by jumping): each
  // pairing's one jump, and its best second jump off the ledge, over take-off points from the
  // edge to 170 short of it, half a unit apart. The best double jump over the 32 ledge is drawn.
  gl::LabTable stairs{"THE STAIR JUMP (feet over the ledge, units)",
                      {"physics", "body", "one jump, 24 ledge", "double jump, 24 ledge",
                       "one jump, 32 ledge", "double jump, 32 ledge"},
                      {}};
  for (Pairing& p : pairings) {
    std::vector<std::string> row{std::string(pr::physics_game(p.physics)), p.label};
    for (const float ledge : {24.0f, 32.0f}) {
      Floor step(false, ledge);
      const std::unique_ptr<Body> b = fresh(step, p);
      const auto run = static_cast<float>(p.run.run_speed);
      for (const bool twice : {false, true}) {
        float best = 0;
        const float pace = twice ? 0.5f : 2.0f;
        std::vector<float> tops;
        const int takes = static_cast<int>(kReachBack / pace) + 1;
        for (int n = 0; n < takes; ++n) {
          tops.push_back(stair(*b, run, ledge, static_cast<float>(n) * pace, twice));
          best = std::max(best, tops.back());
        }
        // Drawn: the nearest take-off that comes within a unit of the best, so bodies whose
        // best is one and the same jump are drawn from the same place.
        float best_before = 0;
        for (size_t n = 0; n < tops.size(); ++n) {
          if (tops[n] < best - kStairTie) continue;
          best_before = static_cast<float>(n) * pace;
          break;
        }
        if (twice && ledge == 32) {
          p.climb.label = p.label;
          p.climb.top = best;
          stair(*b, run, ledge, best_before, twice, &p.climb);
        }
        lab.metric(p.key + ".stair" + std::to_string(int(ledge)) + (twice ? ".double" : ".single"),
                   best, "u");
        row.push_back(fixed(best, 1));
      }
    }
    stairs.rows.push_back(row);
  }
  lab.table(stairs);

  // The collision's places: each pairing answers as the set it plays does.
  gl::LabTable places{"THE COLLISION UNDER EACH BODY",
                      {"physics", "body", "stands half a unit over the floor",
                       "climbs a 28 ledge rising from 12 over", "climbs a 40 ledge from 24 over"},
                      {}};
  for (const Pairing& p : pairings) {
    const bool stands = stands_half_over(*fresh(floor, p));
    const bool near = climbs(*fresh(near_ledge, p), 12);
    const bool far = climbs(*fresh(far_ledge, p), 24);
    lab.metric(p.key + ".places", (stands ? 1 : 0) + (near ? 2 : 0) + (far ? 4 : 0), "bits");
    places.rows.push_back({std::string(pr::physics_game(p.physics)), p.label, yes_no(stands),
                           yes_no(near), yes_no(far)});
  }
  lab.table(places);
  sets_table(lab);
  boxes_table(lab, error);

  for (const std::string_view physics : kWorn) {
    const std::string whose = std::string(pr::physics_game(physics));
    std::string upper = whose;
    for (char& ch : upper) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    const std::string speed_id = "speed-" + std::string(physics);
    if (lab.wants(speed_id)) {
      gl::LineChart c;
      c.spikes = false;
      c.frame = {"SPEED UNDER " + upper + "'S PHYSICS",
                 "a second's run, then four of strafe-jumping",
                 "t (s)",
                 "speed (u/s)",
                 960,
                 420};
      for (const Pairing& p : pairings)
        if (p.physics == physics) c.traces.push_back({p.label, p.run.t, p.run.value});
      c.rules = {300, 320};
      const gl::Chart ch = gl::line_chart(c);
      lab.shot({speed_id,
                ch.title,
                "The three games' bodies with " + whose +
                    "'s physics on a flat floor: forward for a second, then the side key alone "
                    "with the view at the move's best angle, jumping on every landing. The dashed "
                    "lines are a run of 300 and of 320.",
                "the three lines lie together: a body wearing " + whose +
                    "'s physics runs at its speed and gains in the air as it does",
                {{"msec", std::to_string(kMsec)}}},
               gl::to_picture(ch.plot));
    }
    const std::string stair_id = "stair-" + std::string(physics);
    if (lab.wants(stair_id)) {
      gl::LineChart c;
      c.spikes = false;
      c.frame = {"THE STAIR JUMP UNDER " + upper + "'S PHYSICS",
                 "the best double jump onto a 32 ledge and off it",
                 "t after the first jump (s)",
                 "feet over the floor (units)",
                 960,
                 420};
      double low = 1e9, high = -1e9;
      for (const Pairing& p : pairings) {
        if (p.physics != physics) continue;
        c.traces.push_back({p.label, p.climb.t, p.climb.value});
        low = std::min(low, p.climb.top);
        high = std::max(high, p.climb.top);
      }
      c.rules = {32};
      const gl::Chart ch = gl::line_chart(c);
      const bool alike = high - low <= kStairAlike;
      lab.shot({stair_id,
                ch.title,
                "Running at a ledge 32 high, each body's best take-off under " + whose +
                    "'s physics: a jump short of the edge, then the jump held, so a second one "
                    "goes off on the first command that finds ground. Quake II's set climbs a "
                    "step in the air and keeps the rise. Quake's finds ground under feet rising "
                    "at 180 or less, so a command that ends just over the lip jumps again with "
                    "the rise added. Quake III Arena's does neither. The dashed line is the "
                    "ledge.",
                alike ? "the three bodies climb alike: the stair jump is the collision set's, "
                        "whoever wears it"
                      : "one body's second jump leaves the others by " + fixed(high - low, 0) +
                            " units: its best take-off carries a rise the others' do not",
                {{"msec", std::to_string(kMsec)}}},
               gl::to_picture(ch.plot));
    }
  }

  // One body (Quake III Arena's) met rising at the 28 ledge under each set, a millisecond a
  // command: the path of its feet.
  if (lab.wants("ledge")) {
    gl::LineChart c;
    c.spikes = false;
    c.frame = {"A LEDGE 28 HIGH, MET RISING",
               "Quake III Arena's body over each game's collision set",
               "x (units, the ledge's face at 0)",
               "feet over the floor (units)",
               960,
               420};
    for (const std::string_view physics : kGames) {
      const std::unique_ptr<Body> b = make_body(near_ledge, "q3", physics, error);
      b->place({-60, 0, 24 + 6}, {300, 0, 190});
      gl::Trace trace{std::string(pr::physics_game(physics)) + "'s collision", {}, {}};
      for (int i = 0; i < 60; ++i) {
        trace.x.push_back(b->origin().x + 16);
        trace.y.push_back(b->origin().z - 24);
        b->step({}, 5);
      }
      c.traces.push_back(trace);
    }
    c.rules = {28};
    const gl::Chart ch = gl::line_chart(c);
    lab.shot({"ledge",
              ch.title,
              "One body thrown at a ledge 28 high from 6 over the floor, rising at 190: the path "
              "of the front of its feet under each game's collision set. The dashed line is the "
              "ledge's top.",
              "Quake's set stops at the face until the box has risen past the top, while Quake "
              "II's and Quake III Arena's step onto the ledge from under it",
              {{"msec", "5"}}},
             gl::to_picture(ch.plot));
  }
}

const gl::LabSpec kSpec{
    "se-remix-physics",
    gl::LabKind::sim,
    "game:shooters_edge",
    "genres/shooter/pmove.hpp, shooters_edge/games/q2/defs/q2_move.hpp and "
    "shooters_edge/games/q3/defs/q3_move.hpp under classic remix's "
    "cr_physics (games/shooters_edge/profiles/remix_arsenal.hpp, shooter/collision_sets.hpp)",
    "shooter",
    "Does each game's body, wearing another game's physics by cr_physics, run, strafe-jump, swim, "
    "climb and collide like that game? And does each game's box (cr_player_collision) fit where "
    "that game's player would?",
    {},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace

#endif  // SE_BUILT_Q1 && SE_BUILT_Q2 && SE_BUILT_Q3
