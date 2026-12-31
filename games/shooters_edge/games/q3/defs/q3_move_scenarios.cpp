// The course and the scripts of Quake III Arena's move's recording (q3_move_scenarios.hpp). A
// script only ever reads the state the stepper returned, so two steppers that agree are driven
// by the same commands, and two that differ part ways at the first command they differ on.
//
// ge:summary Quake III Arena's move's scenarios: the course's brushes and each scripted run
// ge:keywords q3 q3-move scenarios course scripts strafe-jump random-walk recording
// ge:skill classic shooter testing
// ge:test tests/classic_q3_move_test.cpp
#include "shooters_edge/games/q3/defs/q3_move_scenarios.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "core/libm/libm.hpp"
#include "core/prng.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"

namespace ge::classic {

namespace br = ge::bsp;
namespace sh = ge::shooter;

namespace {

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1,
                   int32_t contents = kQ3Solid, int32_t surface = 0) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  br::WorldBrush b = br::box_brush(lo, hi, contents, "world/wall");
  for (br::WorldSide& s : b.sides) s.flags = surface;
  return b;
}

// The crate's place: a hit inside this box (grown a little) is the crate's.
constexpr float kCrateLo[3] = {1280, 512, 0}, kCrateHi[3] = {1344, 576, 64};

br::BrushWorld course_brushes() {
  br::BrushWorld w;
  w.models.resize(1);
  auto& m = w.models[0];
  m.push_back(box(-256, -1024, -64, 2048, 1024, 0));  // the floor
  // The pool west of it: 120 deep, its surface 8 under the floor's edge (the bank); lava in the
  // north part.
  m.push_back(box(-768, -1024, -144, -256, 1024, -128));
  m.push_back(box(-768, -1024, -128, -256, 512, -8, kQ3Water));
  m.push_back(box(-768, 512, -128, -256, 1024, -8, kQ3Lava));
  // The walls round it all.
  m.push_back(box(-784, -1040, -144, -768, 1040, 1024));
  m.push_back(box(2048, -1040, -144, 2064, 1040, 1024));
  m.push_back(box(-784, 1024, -144, 2064, 1040, 1024));
  m.push_back(box(-784, -1040, -144, 2064, -1024, 1024));
  // Stairs along +x: rises of 4, 8, 16, 18 and 24.
  m.push_back(box(256, -64, 0, 704, 64, 4));
  m.push_back(box(320, -64, 4, 704, 64, 12));
  m.push_back(box(384, -64, 12, 704, 64, 28));
  m.push_back(box(448, -64, 28, 704, 64, 46));
  m.push_back(box(512, -64, 46, 704, 64, 70));
  // A gentle ramp (1 in 4) and a steep one (2 in 1), rising along +x from x 256 to a flat top
  // three quarters of the way along (the fixture's tree calls a slanted brush's leaf solid by
  // its centre, which a ramp cut corner to corner leaves on the slope itself).
  br::WorldBrush gentle = box(256, 192, 0, 512, 448, 48);
  const float g[3] = {-1, 0, 4};
  br::add_side(&gentle, g, -256.0f / 4.1231055f);
  m.push_back(gentle);
  br::WorldBrush steep = box(256, 512, 0, 512, 768, 384);
  const float st[3] = {-2, 0, 1};
  br::add_side(&steep, st, -512.0f / 2.2360679f);
  m.push_back(steep);
  // Floors of four kinds, a unit proud of the floor.
  m.push_back(box(640, -512, 0, 896, -256, 1, kQ3Solid, kQ3SurfSlick));
  m.push_back(box(640, -768, 0, 896, -512, 1, kQ3Solid, kQ3SurfMetalSteps));
  m.push_back(box(896, -512, 0, 1152, -256, 1, kQ3Solid, kQ3SurfNoSteps));
  m.push_back(box(896, -768, 0, 1152, -512, 1, kQ3Solid, kQ3SurfNoDamage));
  // A tunnel only a ducked player fits, a tower to fall from, a pillar, a player clip, the crate.
  m.push_back(box(1280, -128, 44, 1536, 128, 60));
  m.push_back(box(1664, -128, 480, 1920, 128, 512));
  m.push_back(box(1024, 256, 0, 1088, 320, 256));
  m.push_back(box(1536, 640, 0, 1600, 896, 256, kQ3PlayerClip));
  m.push_back(box(kCrateLo[0], kCrateLo[1], kCrateLo[2], kCrateHi[0], kCrateHi[1], kCrateHi[2]));
  return w;
}

Q3Trace course_trace(void* ctx, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end, int32_t pass,
                     int32_t mask) {
  Q3BrushWorld brushes{static_cast<br::BrushTracer*>(ctx)};
  const Q3World base = brushes.world();
  Q3Trace t = base.trace(base.ctx, start, mins, maxs, end, pass, mask);
  if (t.entity == kQ3EntityWorld) {
    // The box's nearest point to the crate decides: a hit that ends against it is the crate's.
    bool crate = true;
    for (int i = 0; i < 3; ++i)
      if (t.end[i] + maxs[i] < kCrateLo[i] - 1 || t.end[i] + mins[i] > kCrateHi[i] + 1)
        crate = false;
    if (crate) t.entity = kQ3CourseCrate;
  }
  return t;
}

int32_t course_contents(void* ctx, Vec3f p, int32_t pass) {
  Q3BrushWorld brushes{static_cast<br::BrushTracer*>(ctx)};
  const Q3World base = brushes.world();
  return base.contents(base.ctx, p, pass);
}

// The endless floor: the box's bottom against the plane z 0, stopped an eighth short of it.
Q3Trace flat_trace(void*, Vec3f start, Vec3f mins, Vec3f /*maxs*/, Vec3f end, int32_t /*pass*/,
                   int32_t mask) {
  Q3Trace t;
  t.end = end;
  if (!(mask & kQ3Solid)) return t;
  const float d1 = start.z + mins.z, d2 = end.z + mins.z;
  if (d1 <= 0) {
    t.start_solid = true;
    if (d2 <= 0) {
      t.all_solid = true;
      t.fraction = 0;
      t.end = start;
      t.entity = kQ3EntityWorld;
    }
    return t;
  }
  if (d2 >= 0.125f || d2 >= d1) return t;
  float f = (d1 - 0.125f) / (d1 - d2);
  if (f < 0) f = 0;
  t.fraction = f;
  t.end = sh::mad(start, f, end - start);
  t.normal = {0, 0, 1};
  t.contents = kQ3Solid;
  t.entity = kQ3EntityWorld;
  return t;
}

int32_t flat_contents(void*, Vec3f p, int32_t /*pass*/) { return p.z < 0 ? kQ3Solid : 0; }

void own_step(void*, Q3PlayerState& ps, Q3Move& m, const Q3World& world) { q3_move(ps, m, world); }

uint64_t fold(uint64_t h, const void* data, size_t n) {
  const auto* p = static_cast<const uint8_t*>(data);
  for (size_t i = 0; i < n; ++i) {
    h ^= p[i];
    h *= 0x100000001b3ull;
  }
  return h;
}

void put(float a[3], Vec3f v) {
  a[0] = v.x;
  a[1] = v.y;
  a[2] = v.z;
}

uint32_t bits(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return u;
}

// One scenario under way.
struct Rec {
  const Q3World& world;
  Q3MoveStepper stepper;
  int every;
  std::vector<std::string>* out;

  const char* name = "";
  Q3PlayerState ps{};
  Q3Move m{};
  int frame = 0;
  int32_t time = 0;
  uint64_t hash = 0;
  // The settings a script may change between commands.
  bool no_footsteps = false, gauntlet_hit = false;
  int32_t fixed_msec = 0;
  bool lined = false;

  void begin(const char* scenario, Vec3f at) {
    name = scenario;
    ps = q3_spawn_state(at);
    m = {};
    frame = 0;
    time = ps.command_time;
    hash = 0xcbf29ce484222325ull;
    no_footsteps = gauntlet_hit = false;
    fixed_msec = 0;
    if (stepper.begin) stepper.begin(stepper.ctx, scenario);
  }

  void line() {
    char buf[512];
    std::snprintf(buf, sizeof buf,
                  "%s %04x %016llx %08x %08x %08x %08x %08x %08x %x %x %x %x %x %x %x %x %x %x "
                  "%x %x %x %08x",
                  name, static_cast<unsigned>(frame), static_cast<unsigned long long>(hash),
                  bits(ps.origin[0]), bits(ps.origin[1]), bits(ps.origin[2]), bits(ps.velocity[0]),
                  bits(ps.velocity[1]), bits(ps.velocity[2]), static_cast<unsigned>(ps.move_flags),
                  static_cast<unsigned>(ps.move_time), static_cast<unsigned>(ps.ground_entity),
                  static_cast<unsigned>(ps.event_sequence), static_cast<unsigned>(ps.events[0]),
                  static_cast<unsigned>(ps.events[1]), static_cast<unsigned>(ps.legs_anim),
                  static_cast<unsigned>(ps.torso_anim), static_cast<unsigned>(ps.weapon),
                  static_cast<unsigned>(ps.weapon_state), static_cast<unsigned>(ps.weapon_time),
                  static_cast<unsigned>(m.touch_count), static_cast<unsigned>(m.water_level),
                  bits(m.xy_speed));
    out->emplace_back(buf);
    lined = true;
  }

  // One command of `msec`.
  void step(int msec, Q3Command c) {
    time += msec;
    c.server_time = time;
    m = {};
    m.cmd = c;
    m.trace_mask = ps.move_type == kQ3MoveDead ? kQ3MaskPlayerSolid & ~kQ3Body : kQ3MaskPlayerSolid;
    m.no_footsteps = no_footsteps;
    m.gauntlet_hit = gauntlet_hit;
    m.fixed_msec = fixed_msec;
    stepper.step(stepper.ctx, ps, m, world);
    hash = fold(hash, &ps, sizeof ps);
    hash = fold(hash, &m.touch_count, sizeof m.touch_count);
    hash = fold(hash, m.touch, sizeof(int32_t) * static_cast<size_t>(m.touch_count));
    const uint32_t outs[9] = {bits(m.mins.x),
                              bits(m.mins.y),
                              bits(m.mins.z),
                              bits(m.maxs.x),
                              bits(m.maxs.y),
                              bits(m.maxs.z),
                              static_cast<uint32_t>(m.water_type),
                              static_cast<uint32_t>(m.water_level),
                              bits(m.xy_speed)};
    hash = fold(hash, outs, sizeof outs);
    lined = false;
    if (frame % every == 0) line();
    ++frame;
  }

  // A jump pad's trigger touched, as the rules do it between commands: a pad not touched on the
  // last command is forgotten first.
  void pad(int32_t number, Vec3f launch) {
    if (ps.jumppad_frame != ps.move_frame_count) {
      ps.jumppad_frame = 0;
      ps.jumppad_entity = 0;
    }
    if (stepper.jump_pad)
      stepper.jump_pad(stepper.ctx, ps, number, launch);
    else
      q3_touch_jump_pad(ps, number, launch);
    hash = fold(hash, &ps, sizeof ps);
  }

  // `n` commands of `msec`, each made by `make(i, command)` from one holding the state's weapon.
  template <class F>
  void run(int n, int msec, F&& make) {
    for (int i = 0; i < n; ++i) {
      Q3Command c{};
      c.weapon = static_cast<uint8_t>(ps.weapon);
      make(i, c);
      step(msec, c);
    }
  }
  void run(int n, int msec, Q3Command c) {
    for (int i = 0; i < n; ++i) step(msec, c);
  }

  void end() {
    if (!lined) line();
  }
};

Q3Command cmd(int forward = 0, int right = 0, int up = 0, float yaw = 0, float pitch = 0,
              int buttons = 0, int weapon = kQ3Machinegun) {
  Q3Command c{};
  c.forward_move = static_cast<int8_t>(forward);
  c.right_move = static_cast<int8_t>(right);
  c.up_move = static_cast<int8_t>(up);
  c.angles[0] = q3_angle_to_short(pitch);
  c.angles[1] = q3_angle_to_short(yaw);
  c.buttons = buttons;
  c.weapon = static_cast<uint8_t>(weapon);
  return c;
}

constexpr Vec3f kFloor{0, 0, 25};  // a unit over where a standing player rests

// The view's yaw that puts a forward-and-sideways wish (`side` 1 right, -1 left) at the angle off
// the velocity that adds the most speed in the air, from the state alone.
float best_strafe_yaw(const Q3PlayerState& ps, int msec, int side) {
  const double vx = ps.velocity[0], vy = ps.velocity[1];
  const double speed = std::sqrt(vx * vx + vy * vy);
  const double wish = ps.speed;
  double off = 0;  // the wish's angle off the velocity, radians
  if (speed > 1) {
    double c = (wish - kQ3AirAccelerate * wish * (msec * 0.001)) / speed;
    if (c > 1) c = 1;
    if (c < -1) c = -1;
    off = core::libm::acos(c);
  }
  const double heading = speed > 1 ? core::libm::atan2(vy, vx) : 0;
  // Forward and right together wish 45 degrees right of the view (a positive angle turns left),
  // and the wish wants to lie `off` to its own side of the velocity.
  const double yaw = heading + side * (0.78539816339744831 - off);
  return static_cast<float>(yaw * (180.0 / 3.14159265358979323846));
}

// A short run up, then forward and a side held, a jump on every landing with the side changed,
// the view turned to the best angle: the strafe jump, kept straight by its alternation.
template <class Each>
void strafe_jump(Rec& r, int n, int msec, Each&& each) {
  int side = 1;
  for (int i = 0; i < n; ++i) {
    if (i * msec < 400) {
      r.step(msec, cmd(127));
    } else {
      const bool grounded = r.ps.ground_entity != kQ3EntityNone;
      if (grounded) side = -side;
      r.step(msec, cmd(127, side * 127, grounded ? 127 : 0, best_strafe_yaw(r.ps, msec, side)));
    }
    each(i);
  }
}

void scripted(Rec& r) {
  // Dropped a unit and left alone until at rest (the ground check catches the fall before the
  // slide meets the floor, which turns it into five small hops first); a run forward and the
  // stop; backwards, sideways, a diagonal; a walk.
  r.begin("stand", kFloor);
  r.run(120, 8, cmd());
  r.end();
  r.begin("run", kFloor);
  r.run(160, 8, cmd(127));
  r.run(120, 8, cmd());
  r.run(100, 8, cmd(-127));
  r.run(100, 8, cmd(0, 127));
  r.run(100, 8, cmd(127, -127, 0, 30));
  r.run(100, 8, cmd(64, 0, 0, 30, 0, kQ3ButtonWalking));
  r.run(60, 8, cmd(127, 0, 0, 30, 0, kQ3ButtonWalking));  // a run clears the walk
  r.end();
  r.begin("frame-times", kFloor);
  for (const int msec : {1, 3, 4, 8, 13, 16, 25, 33, 50, 66}) r.run(40, msec, cmd(127, 60, 0, 10));
  r.end();

  // Jumps: one, one held (no second), pressed afresh on each landing, backwards.
  r.begin("jump", kFloor);
  r.run(30, 8, cmd());
  r.run(150, 8, cmd(0, 0, 127));
  r.run(20, 8, cmd());
  r.run(400, 8,
        [&](int, Q3Command& c) { c = cmd(127, 0, r.ps.ground_entity != kQ3EntityNone ? 127 : 0); });
  r.run(200, 8, [&](int, Q3Command& c) {
    c = cmd(-127, 0, r.ps.ground_entity != kQ3EntityNone ? 127 : 0);
  });
  r.end();

  // Strafe jumps at four frame times.
  static constexpr int kStrafeMsec[] = {3, 8, 16, 33};
  static const char* const kStrafeNames[] = {"strafe-3", "strafe-8", "strafe-16", "strafe-33"};
  for (int k = 0; k < 4; ++k) {
    r.begin(kStrafeNames[k], Vec3f{-128, -900, 25});
    strafe_jump(r, 6000 / kStrafeMsec[k], kStrafeMsec[k], [](int) {});
    r.end();
  }

  // The stairs, up and back down; then at a run from the far side.
  r.begin("stairs", Vec3f{128, 0, 25});
  r.run(30, 8, cmd());
  r.run(420, 8, cmd(127));
  r.run(300, 8, cmd(-127));
  r.run(200, 16, cmd(127, 0, 0, 0, 0, kQ3ButtonWalking));
  r.run(260, 8,
        [&](int, Q3Command& c) { c = cmd(127, 0, r.ps.ground_entity != kQ3EntityNone ? 127 : 0); });
  r.end();

  // The ramps: up the gentle one and back; into the steep one, and dropped onto it.
  r.begin("gentle-ramp", Vec3f{128, 320, 25});
  r.run(30, 8, cmd());
  r.run(260, 8, cmd(127));
  r.run(260, 8, cmd(-127, 30));
  r.run(200, 8,
        [&](int, Q3Command& c) { c = cmd(127, 0, r.ps.ground_entity != kQ3EntityNone ? 127 : 0); });
  r.end();
  r.begin("steep-ramp", Vec3f{128, 640, 25});
  r.run(30, 8, cmd());
  r.run(200, 8, cmd(127));
  r.run(120, 8, cmd(127, 127, 127));
  r.end();
  r.begin("steep-drop", Vec3f{400, 640, 420});
  r.run(260, 8, cmd(0, 0, 0, 180));
  r.end();

  // Ducking: on the floor, a ducked jump, and through the tunnel, where standing up must wait.
  r.begin("duck", Vec3f{1100, 0, 25});
  r.run(30, 8, cmd());
  r.run(60, 8, cmd(127, 0, -127));
  r.run(40, 8, cmd(127, 0, 0));
  r.run(160, 8, cmd(127, 0, -127));
  r.run(200, 8, cmd(127));  // still under the roof for a while
  r.run(120, 8, cmd(-127, 0, -127));
  r.run(60, 8, cmd(0, 0, 127));  // a jump under the roof
  r.end();

  // Water: wading in off the bank, swimming, sinking, up for air, and the jump out.
  r.begin("water", Vec3f{-200, 0, 25});
  r.run(30, 8, cmd());
  r.run(200, 8, cmd(127, 0, 0, 180));
  r.run(150, 8, cmd());
  r.run(150, 8, cmd(0, 0, 127, 180));
  r.run(120, 8, cmd(127, 0, 0, 180, 40));
  r.run(120, 8, cmd(127, 60, 0, 90, -30));
  r.run(600, 8, cmd(127, 0, 0, 0, -10));  // back to the bank and out
  r.end();
  r.begin("water-jump", Vec3f{-300, 0, -16});
  r.run(400, 8, cmd(127));
  r.end();
  r.begin("water-floor", Vec3f{-500, 0, -100});
  r.run(60, 8, cmd());
  r.run(200, 8, cmd(127, 0, 0, 90));
  r.run(120, 8, [&](int, Q3Command& c) {
    c = cmd(127, 0, r.ps.ground_entity != kQ3EntityNone ? 127 : 0, 90, 20);
  });
  r.end();
  r.begin("lava", Vec3f{-500, 700, 25});
  r.run(260, 8, cmd(60, 0, 0, 45));
  r.end();

  // The four floors: slick, metal, silent, harmless; then footsteps off by the server's setting.
  r.begin("slick", Vec3f{600, -384, 25});
  r.run(20, 8, cmd());
  r.run(150, 8, cmd(127));
  r.run(150, 8, cmd(0, 127));
  r.run(150, 8, cmd());
  r.end();
  r.begin("metal", Vec3f{660, -640, 25});
  r.run(300, 8, cmd(127));
  r.end();
  r.begin("silent", Vec3f{900, -384, 25});
  r.run(260, 8, cmd(127));
  r.end();
  r.begin("no-footsteps", kFloor);
  r.no_footsteps = true;
  r.run(260, 8, cmd(127));
  r.end();

  // Falls: off the tower (far), from heights for the other landings, ducked, onto the harmless
  // floor, into the pool.
  r.begin("fall-far", Vec3f{1700, 0, 540});
  r.run(40, 8, cmd());
  r.run(260, 8, cmd(-127));
  r.run(60, 8, cmd(0, 0, 127));  // the landing holds the jump a moment
  r.end();
  static constexpr float kDrops[] = {40, 100, 160, 220, 300};
  static const char* const kDropNames[] = {"fall-40", "fall-100", "fall-160", "fall-220",
                                           "fall-300"};
  for (int k = 0; k < 5; ++k) {
    r.begin(kDropNames[k], Vec3f{0, 200, kDrops[k]});
    r.run(200, 8, cmd());
    r.end();
  }
  r.begin("fall-ducked", Vec3f{0, 200, 220});
  r.run(200, 8, cmd(0, 0, -127));
  r.end();
  r.begin("fall-dead", Vec3f{0, 200, 220});
  r.ps.stats[kQ3StatHealth] = 0;
  r.run(200, 8, cmd());
  r.end();
  r.begin("fall-harmless", Vec3f{1000, -640, 400});
  r.run(260, 8, cmd());
  r.end();
  r.begin("fall-pool", Vec3f{-500, 0, 300});
  r.run(400, 8, cmd());
  r.end();
  r.begin("fall-wade", Vec3f{-262, 0, 200});
  r.run(260, 8, cmd());
  r.end();

  // Walls: head on, at a slant, into the corner, round the pillar, against the player clip and
  // the crate (an entity touched), alive and dead.
  r.begin("walls", Vec3f{1900, 900, 25});
  r.run(20, 8, cmd());
  r.run(120, 8, cmd(127));
  r.run(120, 8, cmd(127, 0, 0, 45));
  r.run(120, 8, cmd(127, 0, 0, 80));
  r.run(120, 8, cmd(127, -127, 127, 45));
  r.end();
  r.begin("pillar", Vec3f{900, 290, 25});
  r.run(200, 8, cmd(127, 0, 0, 2));
  r.run(200, 8, cmd(127, 40, 0, -3));
  r.end();
  r.begin("clip", Vec3f{1400, 760, 25});
  r.run(200, 8, cmd(127));
  r.end();
  r.begin("crate", Vec3f{1200, 540, 25});
  r.run(120, 8, cmd(127));
  r.run(60, 8, cmd(0, 0, 127));
  r.run(200, 8,
        [&](int, Q3Command& c) { c = cmd(127, 0, r.ps.ground_entity != kQ3EntityNone ? 127 : 0); });
  r.end();
  r.begin("crate-top", Vec3f{1312, 544, 100});
  r.run(120, 8, cmd());
  r.run(100, 8, cmd(60));
  r.end();
  r.begin("in-solid", Vec3f{1056, 288, 100});  // inside the pillar: nowhere near is free
  r.run(60, 8, cmd(127));
  r.end();
  r.begin("in-solid-edge", Vec3f{1088.5f + 14, 288, 30});  // a unit inside its face
  r.run(60, 8, cmd(127));
  r.end();

  // The weapon's clock: fire, hold fire, run dry, switch (owned and not), haste, the gauntlet.
  r.begin("weapon", kFloor);
  r.ps.ammo[kQ3Machinegun] = 12;
  r.ps.stats[kQ3StatWeapons] |= (1 << kQ3Shotgun) | (1 << kQ3Railgun) | (1 << kQ3LightningGun);
  r.ps.ammo[kQ3Shotgun] = 3;
  r.ps.ammo[kQ3Railgun] = -1;
  r.ps.ammo[kQ3LightningGun] = 40;
  r.run(30, 8, cmd());
  r.run(200, 8, cmd(0, 0, 0, 0, 0, kQ3ButtonAttack));  // runs dry
  r.run(20, 8, cmd());
  r.run(400, 8, cmd(0, 0, 0, 0, 0, kQ3ButtonAttack, kQ3Shotgun));
  r.run(60, 8, cmd(0, 0, 0, 0, 0, 0, kQ3RocketLauncher));  // not owned
  r.run(300, 8, cmd(0, 0, 0, 0, 0, kQ3ButtonAttack, kQ3Railgun));
  r.run(30, 8, cmd(0, 0, 0, 0, 0, 0, kQ3LightningGun));
  r.run(10, 8, cmd(0, 0, 0, 0, 0, 0, kQ3Railgun));  // changed mind while lowering
  r.run(100, 8, cmd(0, 0, 0, 0, 0, kQ3ButtonAttack, kQ3LightningGun));
  r.ps.powerups[kQ3PowerHaste] = 99999;
  r.run(300, 8, cmd(0, 0, 0, 0, 0, kQ3ButtonAttack, kQ3Railgun));
  r.run(100, 8, cmd(0, 0, 0, 0, 0, kQ3ButtonAttack, kQ3Gauntlet));
  r.gauntlet_hit = true;
  r.run(150, 8, cmd(0, 0, 0, 0, 0, kQ3ButtonAttack, kQ3Gauntlet));
  r.run(60, 8, cmd(0, 0, 0, 0, 0, kQ3ButtonAttack, 99));  // no such weapon
  r.end();
  r.begin("respawned", kFloor);
  r.ps.move_flags |= kQ3MfRespawned;
  r.run(60, 8, cmd(127, 0, 127, 0, 0, kQ3ButtonAttack));  // held from before the spawn
  r.run(10, 8, cmd(127));
  r.run(60, 8, cmd(127, 0, 127, 0, 0, kQ3ButtonAttack));
  r.end();

  // Holdables: a medkit kept at full health and used when hurt; the teleporter; the button held.
  r.begin("holdable", kFloor);
  r.ps.stats[kQ3StatHoldable] = q3_find_item("holdable_medkit");
  r.ps.stats[kQ3StatHealth] = 125;
  r.run(20, 8, cmd(0, 0, 0, 0, 0, kQ3ButtonUseHoldable));
  r.ps.stats[kQ3StatHealth] = 60;
  r.run(20, 8, cmd(0, 0, 0, 0, 0, kQ3ButtonUseHoldable));
  r.ps.stats[kQ3StatHoldable] = q3_find_item("holdable_teleporter");
  r.run(20, 8, cmd(0, 0, 0, 0, 0, kQ3ButtonUseHoldable));  // still held: not used
  r.run(5, 8, cmd());
  r.run(20, 8, cmd(0, 0, 0, 0, 0, kQ3ButtonUseHoldable | kQ3ButtonAttack));
  r.end();

  // The gesture, talk, the pitch's stop, a view turned by a delta.
  r.begin("gesture-talk", kFloor);
  r.run(30, 8, cmd(0, 0, 0, 0, 0, kQ3ButtonGesture));
  r.run(300, 8, cmd(60, 0, 0, 0, 0, kQ3ButtonGesture));
  r.run(60, 8, cmd(127, 127, 127, 0, 0, kQ3ButtonTalk | kQ3ButtonAttack));
  r.run(30, 8, cmd(127));
  r.end();
  r.begin("view", kFloor);
  r.ps.delta_angles[1] = q3_angle_to_short(135);
  r.run(40, 8, cmd(127, 0, 0, 0, 80));
  r.run(40, 8, cmd(127, 0, 0, 0, 95));  // past the stop: the delta gives
  r.run(40, 8, cmd(127, 0, 0, 300, -120));
  r.run(40, 8, cmd(127, 0, 0, -200, 0));
  r.run(40, 8, [](int i, Q3Command& c) {
    c = cmd(127, 40);
    c.angles[2] = q3_angle_to_short(static_cast<float>(i) * 3);  // a rolled view
  });
  r.end();

  // The dead: sliding to a stop, falling, no view; knocked back; a timed landing.
  r.begin("dead", kFloor);
  r.run(100, 8, cmd(127));
  r.ps.move_type = kQ3MoveDead;
  r.ps.stats[kQ3StatHealth] = -10;
  r.run(120, 8, cmd(127, 0, 127, 90, 0, kQ3ButtonAttack));
  r.ps.velocity[2] = 400;
  r.ps.velocity[0] = 150;
  r.run(260, 8, cmd());
  r.end();
  r.begin("knockback", kFloor);
  r.run(30, 8, cmd());
  r.ps.velocity[0] = 600;
  r.ps.velocity[2] = 200;
  r.ps.move_flags |= kQ3MfTimeKnockback;
  r.ps.move_time = 200;
  r.run(160, 8, cmd(-127));
  r.ps.velocity[1] = 500;
  r.ps.move_flags |= kQ3MfTimeKnockback;
  r.ps.move_time = 100;
  r.run(120, 8, cmd(127));  // on the ground: no friction while it lasts
  r.end();

  // Spectators, noclip, the frozen, the intermission.
  r.begin("spectator", Vec3f{0, 0, 200});
  r.ps.move_type = kQ3MoveSpectator;
  r.ps.persistant[kQ3PersTeam] = kQ3TeamSpectator;
  r.ps.speed = 400;
  r.run(120, 8, cmd(127, 0, 0, 0, 30));
  r.run(120, 8, cmd(127, 60, 60, 90, -20));
  r.run(200, 8, cmd(127, 0, -127, 200, 60));  // down into the floor: stopped
  r.run(60, 8, cmd());
  r.end();
  r.begin("noclip", Vec3f{0, 0, 200});
  r.ps.move_type = kQ3MoveNoclip;
  r.run(100, 8, cmd(127, 0, 0, 0, 60));  // down through the floor
  r.run(100, 8, cmd(-60, 127, 127, 45, 0));
  r.run(80, 8, cmd());
  r.end();
  r.begin("frozen", kFloor);
  r.run(40, 8, cmd(127));
  r.ps.move_type = kQ3MoveFreeze;
  r.run(20, 8, cmd(127, 0, 127, 90));
  r.ps.move_type = kQ3MoveIntermission;
  r.run(20, 8, cmd(127, 0, 127, 180, 0, kQ3ButtonAttack));
  r.ps.move_type = kQ3MoveSoloIntermission;
  r.run(20, 8, cmd(127, 0, 127, 270));
  r.end();

  // Flight, the grapple's pull, and the sphere of the invulnerable.
  r.begin("flight", kFloor);
  r.run(20, 8, cmd());
  r.ps.powerups[kQ3PowerFlight] = 99999;
  r.run(150, 8, cmd(127, 0, 127, 0, -30));
  r.run(150, 8, cmd(127, 60, 0, 120, 10));
  r.run(200, 8, cmd(127, 0, -127, 240, 50));
  r.run(100, 8, cmd());
  r.ps.powerups[kQ3PowerFlight] = 0;
  r.run(200, 8, cmd());
  r.end();
  r.begin("grapple", kFloor);
  r.run(20, 8, cmd());
  r.ps.move_flags |= kQ3MfGrapplePull;
  put(r.ps.grapple_point, Vec3f{600, 300, 400});
  r.run(200, 8, cmd(0, 127, 0, 20, -30));
  r.run(100, 8, cmd(127, 0, 0, 200, 0));
  r.ps.move_flags &= ~kQ3MfGrapplePull;
  r.run(200, 8, cmd());
  r.end();
  r.begin("invulnerable", kFloor);
  r.run(20, 8, cmd());
  r.ps.powerups[kQ3PowerInvulnerability] = 99999;
  r.run(60, 8, cmd(127));
  r.ps.move_flags |= kQ3MfInvulExpand;
  r.run(60, 8, cmd(127, 0, 127));
  r.ps.powerups[kQ3PowerInvulnerability] = 0;
  r.run(60, 8, cmd(127));
  r.end();

  // Jump pads: a flat launch touched for three commands running (one event), flown and landed; a
  // steep one; one straight up and one straight down; a launch of exactly 45 degrees; the same
  // pad again after a command without it (its event again); a spectator, the flight power and
  // the dead are not launched.
  r.begin("jump-pad", kFloor);
  r.run(40, 8, cmd(127));
  for (int i = 0; i < 3; ++i) {
    r.pad(7, Vec3f{400, 0, 300});
    r.step(8, cmd(127));
  }
  r.run(200, 8, cmd(127));
  r.pad(9, Vec3f{-60, 80, 700});
  r.run(260, 8, cmd());
  r.pad(11, Vec3f{0, 0, 500});
  r.run(180, 8, cmd(0, 127));
  r.pad(12, Vec3f{0, 0, -200});
  r.run(20, 8, cmd());
  r.pad(13, Vec3f{300, 0, 300});
  r.run(140, 8, cmd());
  r.pad(13, Vec3f{-300, 0, 300});
  r.run(140, 8, cmd());
  r.ps.move_type = kQ3MoveSpectator;
  r.pad(14, Vec3f{0, 0, 900});
  r.run(10, 8, cmd());
  r.ps.move_type = kQ3MoveNormal;
  r.ps.powerups[kQ3PowerFlight] = r.time + 30000;
  r.pad(15, Vec3f{0, 0, 900});
  r.run(10, 8, cmd());
  r.ps.powerups[kQ3PowerFlight] = 0;
  r.ps.move_type = kQ3MoveDead;
  r.ps.stats[kQ3StatHealth] = 0;
  r.pad(16, Vec3f{0, 0, 900});
  r.run(60, 8, cmd());
  r.end();

  // Long commands (cut into steps), a jump held through one, a command from the past, a jump of
  // more than a second; fixed steps of 8 under commands of every length.
  r.begin("long-commands", kFloor);
  r.run(10, 8, cmd());
  r.run(20, 100, cmd(127, 0, 0, 20));
  r.run(10, 200, cmd(127, 0, 127, 40));
  r.run(4, 700, cmd(127, 60, 127, 60));
  r.run(2, 2500, cmd(-127, 0, 0, 0));
  {
    Q3Command old = cmd(127);
    r.time -= 500;  // older than the state's time: nothing moves
    r.step(8, old);
    r.time = r.ps.command_time;
  }
  r.run(20, 8, cmd(127));
  r.end();
  r.begin("fixed-steps", kFloor);
  r.fixed_msec = 8;
  for (const int msec : {3, 5, 8, 11, 16, 20, 33, 50, 100})
    r.run(30, msec, [&](int, Q3Command& c) {
      c = cmd(127, 127, r.ps.ground_entity != kQ3EntityNone ? 127 : 0, 25);
    });
  r.end();

  // Low gravity and a faster player (haste's speed), strafe jumping.
  r.begin("low-gravity", Vec3f{-128, -900, 25});
  r.ps.gravity = 100;
  r.ps.speed = 416;
  strafe_jump(r, 500, 8, [](int) {});
  r.end();
}

// A seeded walk: blocks of commands with random wishes, turns, buttons, weapons and frame
// times, the player dropped somewhere new on the course now and then, and its state shaken (a
// push, a power, a death).
// Now and then something happens to the walker that no command asks for: one draw in five
// picks one of these.
using Upset = void (*)(Rec&, core::Rng&);
constexpr Upset kUpsets[] = {
    [](Rec& r, core::Rng& rng) {  // a push
      for (int axis = 0; axis < 3; ++axis)
        r.ps.velocity[axis] +=
            static_cast<float>(core::int_in(rng, axis < 2 ? -700 : 0, axis < 2 ? 700 : 600));
      r.ps.move_flags |= kQ3MfTimeKnockback;
      r.ps.move_time = core::int_in(rng, 50, 200);
    },
    [](Rec& r, core::Rng&) {  // haste on or off, and the speed it gives
      const bool on = r.ps.powerups[kQ3PowerHaste] == 0;
      r.ps.powerups[kQ3PowerHaste] = on ? 99999 : 0;
      r.ps.speed = on ? 416 : 320;
    },
    [](Rec& r, core::Rng&) {  // flight on or off
      r.ps.powerups[kQ3PowerFlight] = r.ps.powerups[kQ3PowerFlight] ? 0 : 99999;
    },
    [](Rec& r, core::Rng&) {  // dead for a block or two, then up again
      const bool dies = r.ps.move_type == kQ3MoveNormal;
      r.ps.move_type = dies ? kQ3MoveDead : kQ3MoveNormal;
      r.ps.stats[kQ3StatHealth] = dies ? 0 : 100;
      if (dies) return;
      r.ps.weapon = kQ3Machinegun;
      r.ps.move_flags |= kQ3MfRespawned;
    },
    [](Rec& r, core::Rng& rng) {  // something to use
      const char* const holdable =
          core::int_in(rng, 0, 1) ? "holdable_medkit" : "holdable_teleporter";
      r.ps.stats[kQ3StatHoldable] = q3_find_item(holdable);
    },
    [](Rec& r, core::Rng&) { r.ps.gravity = r.ps.gravity == 800 ? 300 : 800; },
    [](Rec& r, core::Rng&) { r.gauntlet_hit = !r.gauntlet_hit; },
    [](Rec& r, core::Rng&) { r.fixed_msec = r.fixed_msec ? 0 : 8; },
};

// A block of a random walk: one command held for some steps, the view turning through it.
struct WalkBlock {
  int forward, right, up_kind, any_up, buttons, weapon, msec, steps;
  float yaw_rate, pitch_to;
  // The up wish by its kind: none, none, a hop off the ground, held, a duck, any.
  int up(const Rec& r) const {
    const int kinds[] = {0, 0, r.ps.ground_entity != kQ3EntityNone ? 127 : 0, 127, -127, any_up};
    return kinds[up_kind];
  }
};

WalkBlock draw_block(const Rec& r, core::Rng& rng) {
  static constexpr int kMsec[] = {3, 4, 8, 8, 8, 13, 16, 25, 33, 50, 66, 120};
  const auto wish = [&rng] {
    return core::int_in(rng, 0, 3) ? core::int_in(rng, -1, 1) * 127 : core::int_in(rng, -127, 127);
  };
  WalkBlock b{};
  b.forward = wish();
  b.right = wish();
  b.up_kind = core::int_in(rng, 0, 5);
  b.yaw_rate = static_cast<float>(core::range(rng, -4, 4));
  b.pitch_to = static_cast<float>(core::range(rng, -100, 100));
  constexpr struct {
    int one_in, button;
  } kPresses[] = {{3, kQ3ButtonAttack},
                  {6, kQ3ButtonWalking},
                  {12, kQ3ButtonUseHoldable},
                  {16, kQ3ButtonGesture},
                  {30, kQ3ButtonTalk}};
  for (const auto& press : kPresses)
    if (core::int_in(rng, 0, press.one_in - 1) == 0) b.buttons |= press.button;
  b.weapon = core::int_in(rng, 0, 3) ? r.ps.weapon : core::int_in(rng, 0, 11);
  b.any_up = core::int_in(rng, -127, 127);
  b.msec = kMsec[core::int_in(rng, 0, static_cast<int32_t>(std::size(kMsec)) - 1)];
  b.steps = core::int_in(rng, 4, 40);
  return b;
}

void random_walk(Rec& r, const char* name, uint32_t seed, int blocks) {
  static constexpr Vec3f kPlaces[] = {
      {0, 0, 25},      {128, 0, 25},    {128, 320, 25},  {128, 640, 25},   {1100, 0, 25},
      {-300, 0, -16},  {-500, 0, -100}, {600, -384, 25}, {660, -640, 25},  {1700, 0, 540},
      {1900, 900, 25}, {900, 290, 25},  {1200, 540, 25}, {-500, 700, 25},  {480, 0, 80},
      {400, 320, 100}, {1400, 0, 25},   {-262, 0, 60},   {1312, 544, 100}, {1000, -640, 200},
  };
  core::Rng rng = core::make_rng(seed);
  r.begin(name, kPlaces[0]);
  r.ps.stats[kQ3StatWeapons] = 0x7fe;  // every weapon
  for (int w = kQ3Gauntlet; w < kQ3WeaponCount; ++w) r.ps.ammo[w] = 30;
  r.ps.ammo[kQ3Gauntlet] = -1;
  float yaw = 0, pitch = 0;
  for (int b = 0; b < blocks; ++b) {
    if (core::int_in(rng, 0, 9) == 0) {
      const Vec3f at = kPlaces[core::int_in(rng, 0, static_cast<int32_t>(std::size(kPlaces)) - 1)];
      put(r.ps.origin, at);
      r.ps.velocity[0] = r.ps.velocity[1] = r.ps.velocity[2] = 0;
      r.ps.ground_entity = kQ3EntityNone;
    }
    const auto upset = static_cast<size_t>(core::int_in(rng, 0, 39));
    if (upset < std::size(kUpsets)) kUpsets[upset](r, rng);
    const WalkBlock block = draw_block(r, rng);
    for (int i = 0; i < block.steps; ++i) {
      yaw += block.yaw_rate;
      pitch += (block.pitch_to - pitch) * 0.1f;
      r.step(block.msec,
             cmd(block.forward, block.right, block.up(r), yaw, pitch, block.buttons, block.weapon));
    }
  }
  r.end();
}

}  // namespace

Q3World Q3MoveCourse::world() { return {tracer.get(), course_trace, course_contents}; }

std::unique_ptr<Q3MoveCourse> q3_move_course(std::string* error) {
  auto course = std::make_unique<Q3MoveCourse>();
  std::vector<uint8_t> bytes;
  if (!br::write_brush_world(course_brushes(), &bytes, error)) return nullptr;
  if (!br::read_bsp(bytes, &course->map, error)) return nullptr;
  course->tracer = std::make_unique<br::BrushTracer>(course->map);
  return course;
}

Q3PlayerState q3_spawn_state(Vec3f origin) {
  Q3PlayerState ps{};
  ps.command_time = 1000;
  put(ps.origin, origin);
  ps.gravity = kQ3DefaultGravity;
  ps.speed = kQ3DefaultSpeed;
  ps.ground_entity = kQ3EntityNone;
  ps.view_height = kQ3ViewStand;
  ps.weapon = kQ3Machinegun;
  ps.weapon_state = kQ3WeaponReady;
  ps.legs_anim = kQ3LegsIdle;
  ps.torso_anim = kQ3TorsoStand;
  ps.stats[kQ3StatHealth] = 100;
  ps.stats[kQ3StatMaxHealth] = 100;
  ps.stats[kQ3StatWeapons] = (1 << kQ3Gauntlet) | (1 << kQ3Machinegun);
  ps.ammo[kQ3Gauntlet] = -1;
  ps.ammo[kQ3Machinegun] = 100;
  return ps;
}

std::vector<std::string> q3_move_recording(const Q3World& world, Q3MoveStepper stepper, int every) {
  if (!stepper.step) stepper.step = own_step;
  std::vector<std::string> lines;
  Rec r{world, stepper, every < 1 ? 1 : every, &lines};
  scripted(r);
  random_walk(r, "walk-1", 1, 220);
  random_walk(r, "walk-2", 20260112, 220);
  random_walk(r, "walk-3", 0x9e3779b9u, 220);
  random_walk(r, "walk-4", 46, 220);
  return lines;
}

std::vector<float> q3_strafe_jump_speeds(const Q3World& world, int commands, int msec) {
  std::vector<std::string> unused;
  Rec r{world, {nullptr, own_step, nullptr, nullptr}, 1 << 30, &unused};
  r.begin("chart", kFloor);
  std::vector<float> speeds;
  speeds.reserve(static_cast<size_t>(commands));
  strafe_jump(r, commands, msec, [&](int) { speeds.push_back(r.m.xy_speed); });
  return speeds;
}

Q3World q3_flat_world() { return {nullptr, flat_trace, flat_contents}; }

}  // namespace ge::classic
