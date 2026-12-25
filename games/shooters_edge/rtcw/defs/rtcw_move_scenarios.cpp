// The course and the scripts of Return to Castle Wolfenstein's move's recording
// (rtcw_move_scenarios.hpp). A script reads only the state its stepper handed back, so two steppers
// that agree are driven by the same commands, and two that differ part ways at the first command
// they differ on.
//
// ge:summary Return to Castle Wolfenstein's move's scenarios: the course's brushes and each run
// ge:keywords rtcw rtcw-move scenarios course scripts sprint lean ladder random-walk recording
// ge:skill classic shooter testing
// ge:test tests/rtcw_move_test.cpp
#include "shooters_edge/rtcw/defs/rtcw_move_scenarios.hpp"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

#include "brush/read.hpp"
#include "brush/write.hpp"
#include "core/libm/libm.hpp"
#include "core/prng.hpp"

namespace ge::classic {

namespace br = ge::brush;

namespace {

// Surface flags the course's floors carry, as the game names a floor's sound and grip.
constexpr int32_t kSlick = 0x2, kNoDamage = 0x1, kMetal = 0x1000, kNoSteps = 0x2000,
                  kWood = 0x40000;
// The weapons both releases number alike, and the cast's plain soldier.
constexpr int32_t kKnife = 1, kPistol = 2, kMachineGun = 3, kGrenade = 6, kRotary = 8;
constexpr int32_t kSoldierCharacter = 1;

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1,
                   int32_t contents = kRtcwSolid, int32_t surface = 0) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  br::WorldBrush b = br::box_brush(lo, hi, contents, "course/wall");
  for (br::WorldSide& s : b.sides) s.flags = surface;
  return b;
}

constexpr float kCrateLo[3] = {1280, 512, 0}, kCrateHi[3] = {1344, 576, 64};

// The course: a floor at z 0 from x -256 to 2048; the pools west of it; the stairs, ramps,
// floors, ladder, tunnel, tower and pillar east of the start.
br::BrushWorld course_brushes() {
  br::BrushWorld w;
  w.models.resize(1);
  auto& m = w.models[0];
  m.push_back(box(-256, -1024, -64, 2048, 1024, 0));
  // Three pools west, 120 deep under a bank 8 high: water south, slime in the middle, lava north.
  m.push_back(box(-768, -1024, -144, -256, 1024, -128));
  m.push_back(box(-768, -1024, -128, -256, 0, -8, kRtcwWater));
  m.push_back(box(-768, 0, -128, -256, 512, -8, kRtcwSlime));
  m.push_back(box(-768, 512, -128, -256, 1024, -8, kRtcwLava));
  // The walls.
  m.push_back(box(-784, -1040, -144, -768, 1040, 1024));
  m.push_back(box(2048, -1040, -144, 2064, 1040, 1024));
  m.push_back(box(-784, 1024, -144, 2064, 1040, 1024));
  m.push_back(box(-784, -1040, -144, 2064, -1024, 1024));
  // Stairs along +x with rises of 4, 8, 16, 18 and 24.
  m.push_back(box(256, -64, 0, 704, 64, 4));
  m.push_back(box(320, -64, 4, 704, 64, 12));
  m.push_back(box(384, -64, 12, 704, 64, 28));
  m.push_back(box(448, -64, 28, 704, 64, 46));
  m.push_back(box(512, -64, 46, 704, 64, 70));
  // A gentle ramp (1 in 4) and a steep one (2 in 1), each ending in a flat top.
  br::WorldBrush gentle = box(256, 192, 0, 512, 448, 48);
  const float g[3] = {-1, 0, 4};
  br::add_side(&gentle, g, -256.0f / 4.1231055f);
  m.push_back(gentle);
  br::WorldBrush steep = box(256, 512, 0, 512, 768, 384);
  const float st[3] = {-2, 0, 1};
  br::add_side(&steep, st, -512.0f / 2.2360679f);
  m.push_back(steep);
  // Floors of four kinds, a unit proud of the floor.
  m.push_back(box(640, -512, 0, 896, -256, 1, kRtcwSolid, kSlick));
  m.push_back(box(640, -768, 0, 896, -512, 1, kRtcwSolid, kMetal));
  m.push_back(box(896, -512, 0, 1152, -256, 1, kRtcwSolid, kNoSteps));
  m.push_back(box(896, -768, 0, 1152, -512, 1, kRtcwSolid, kWood | kNoDamage));
  // A ladder: a wall 320 high whose faces are rungs, facing -x at x 1600.
  m.push_back(box(1600, -448, 0, 1616, -320, 320, kRtcwSolid, kRtcwSurfLadder));
  m.push_back(box(1616, -448, 304, 1856, -320, 320));  // the ledge it leads to
  // A tunnel only a crouching player fits, a tower to fall from, a pillar, a player clip, the
  // crate.
  m.push_back(box(1280, -128, 52, 1536, 128, 68));
  m.push_back(box(1664, -128, 480, 1920, 128, 512));
  m.push_back(box(1024, 256, 0, 1088, 320, 256));
  m.push_back(box(1536, 640, 0, 1600, 896, 256, kRtcwPlayerClip));
  m.push_back(box(kCrateLo[0], kCrateLo[1], kCrateLo[2], kCrateHi[0], kCrateHi[1], kCrateHi[2]));
  return w;
}

RtcwTrace course_trace(void* ctx, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end, int32_t /*pass*/,
                       int32_t mask) {
  auto& c = *static_cast<RtcwMoveCourse::Side*>(ctx);
  const float s[3] = {start.x, start.y, start.z}, e[3] = {end.x, end.y, end.z};
  const float lo[3] = {mins.x, mins.y, mins.z}, hi[3] = {maxs.x, maxs.y, maxs.z};
  const br::Trace t =
      c.capsule ? c.tracer->trace_capsule(s, e, lo, hi, mask) : c.tracer->trace(s, e, lo, hi, mask);
  RtcwTrace out;
  out.all_solid = t.all_solid;
  out.start_solid = t.start_solid;
  out.fraction = t.fraction;
  out.end = {t.end[0], t.end[1], t.end[2]};
  out.normal = {t.plane.n[0], t.plane.n[1], t.plane.n[2]};
  out.surface_flags = t.flags;
  out.contents = t.contents;
  out.entity = t.fraction != 1 || t.start_solid ? kRtcwEntityWorld : kRtcwEntityNone;
  if (out.entity == kRtcwEntityWorld) {
    bool crate = true;
    for (int i = 0; i < 3; ++i)
      if (t.end[i] + hi[i] < kCrateLo[i] - 1 || t.end[i] + lo[i] > kCrateHi[i] + 1) crate = false;
    if (crate) out.entity = kRtcwCourseCrate;
  }
  return out;
}

int32_t course_contents(void* ctx, Vec3f p, int32_t /*pass*/) {
  const float at[3] = {p.x, p.y, p.z};
  return static_cast<RtcwMoveCourse::Side*>(ctx)->tracer->contents(at);
}

uint64_t fold(uint64_t h, const void* data, size_t n) {
  const auto* p = static_cast<const uint8_t*>(data);
  for (size_t i = 0; i < n; ++i) {
    h ^= p[i];
    h *= 0x100000001b3ull;
  }
  return h;
}

uint32_t bits(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return u;
}

uint32_t name_seed(const char* name) {
  uint32_t h = 2166136261u;
  for (const char* p = name; *p; ++p) h = (h ^ static_cast<uint8_t>(*p)) * 16777619u;
  return h;
}

int32_t roll(void* ctx) { return core::int_in(*static_cast<core::Rng*>(ctx), 0, 0x7fff); }

// One scenario under way.
struct Rec {
  const RtcwWorld& world;
  RtcwMoveRules rules;
  RtcwMoveStepper stepper;
  int every;
  std::vector<std::string>* out;

  const char* name = "";
  RtcwPlayerState ps{};
  RtcwMoveKeep keep{};
  RtcwMove m{};
  RtcwCommand last{};
  core::Rng dice{1};
  int frame = 0;
  int32_t time = 0;
  uint64_t hash = 0;
  bool no_footsteps = false, no_weapon_clips = false;
  int32_t fixed_msec = 0;
  bool lined = false;

  void begin(const char* scenario, Vec3f at) {
    name = scenario;
    ps = rtcw_spawn_state(at);
    keep = {};
    m = {};
    last = {};
    last.server_time = ps.command_time;
    dice = core::make_rng(name_seed(scenario));
    frame = 0;
    time = ps.command_time;
    hash = 0xcbf29ce484222325ull;
    no_footsteps = no_weapon_clips = false;
    fixed_msec = 0;
    if (stepper.begin) stepper.begin(stepper.ctx, scenario);
  }

  void line() {
    char buf[600];
    std::snprintf(
        buf, sizeof buf,
        "%s %04x %016llx %08x %08x %08x %08x %08x %08x %08x %x %x %x %x %x %x %x %x %x %x %x %x "
        "%x %x %x %x %08x",
        name, static_cast<unsigned>(frame), static_cast<unsigned long long>(hash),
        bits(ps.origin[0]), bits(ps.origin[1]), bits(ps.origin[2]), bits(ps.velocity[0]),
        bits(ps.velocity[1]), bits(ps.velocity[2]), bits(ps.lean),
        static_cast<unsigned>(ps.move_flags), static_cast<unsigned>(ps.move_time),
        static_cast<unsigned>(ps.ground_entity), static_cast<unsigned>(ps.event_sequence),
        static_cast<unsigned>(ps.events[0]), static_cast<unsigned>(ps.events[1]),
        static_cast<unsigned>(ps.view_height), static_cast<unsigned>(ps.sprint_time),
        static_cast<unsigned>(ps.weapon), static_cast<unsigned>(ps.weapon_state),
        static_cast<unsigned>(ps.weapon_time), static_cast<unsigned>(ps.ammo_clip[ps.weapon & 63]),
        static_cast<unsigned>(ps.weapon_heat), static_cast<unsigned>(ps.aim_spread),
        static_cast<unsigned>(m.touch_count), static_cast<unsigned>(m.water_level),
        bits(m.xy_speed));
    out->emplace_back(buf);
    lined = true;
  }

  // One command of `msec`.
  void step(int msec, RtcwCommand c) {
    time += msec;
    c.server_time = time;
    m = {};
    m.cmd = c;
    m.old_cmd = last;
    m.trace_mask = ps.stats[kRtcwStatHealth] <= 0 ? kRtcwMaskDeadSolid : kRtcwMaskPlayerSolid;
    m.no_footsteps = no_footsteps;
    m.no_weapon_clips = no_weapon_clips;
    m.fixed_msec = fixed_msec;
    m.dice = {&dice, roll};
    stepper.step(stepper.ctx, ps, keep, m, world, rules);
    last = c;
    hash = fold(hash, &ps, sizeof ps);
    hash = fold(hash, &keep, offsetof(RtcwMoveKeep, run_frame));
    hash = fold(hash, &m.touch_count, sizeof m.touch_count);
    hash = fold(hash, m.touch, sizeof(int32_t) * static_cast<size_t>(m.touch_count & 31));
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

  void run(int n, int msec, const RtcwCommand& c) {
    for (int i = 0; i < n; ++i) step(msec, c);
  }

  void end() {
    if (!lined) line();
  }
};

RtcwCommand cmd(int forward = 0, int right = 0, int up = 0, float yaw = 0, float pitch = 0,
                int buttons = 0, int weapon_buttons = 0, int weapon = kMachineGun) {
  RtcwCommand c{};
  c.forward_move = static_cast<int8_t>(forward);
  c.right_move = static_cast<int8_t>(right);
  c.up_move = static_cast<int8_t>(up);
  c.angles[0] = rtcw_angle_to_short(pitch);
  c.angles[1] = rtcw_angle_to_short(yaw);
  c.buttons = static_cast<uint8_t>(buttons);
  c.weapon_buttons = static_cast<uint8_t>(weapon_buttons);
  c.weapon = static_cast<uint8_t>(weapon);
  return c;
}

constexpr Vec3f kFloor{0, 0, 25};  // a unit over where a standing player rests

// The view's yaw that puts a forward-and-sideways wish at the angle off the velocity that adds
// the most speed in the air (`side` 1 right, -1 left), from the state alone.
float best_strafe_yaw(const RtcwPlayerState& ps, int msec, int side) {
  const double vx = ps.velocity[0], vy = ps.velocity[1];
  const double speed = std::sqrt(vx * vx + vy * vy);
  const double wish = static_cast<double>(ps.speed) * kRtcwRunSpeedScale;
  double off = 0;
  if (speed > 1) {
    double c = (wish - wish * (msec * 0.001)) / speed;
    if (c > 1) c = 1;
    if (c < -1) c = -1;
    off = core::libm::acos(c);
  }
  const double heading = speed > 1 ? core::libm::atan2(vy, vx) : 0;
  const double yaw = heading + side * (0.78539816339744831 - off);
  return static_cast<float>(yaw * (180.0 / 3.14159265358979323846));
}

void strafe_jump(Rec& r, int n, int msec) {
  int side = 1;
  for (int i = 0; i < n; ++i) {
    if (i * msec < 400) {
      r.step(msec, cmd(127));
      continue;
    }
    const bool grounded = r.ps.ground_entity != kRtcwEntityNone;
    if (grounded) side = -side;
    r.step(msec, cmd(127, side * 127, grounded ? 127 : 0, best_strafe_yaw(r.ps, msec, side)));
  }
}

void walking(Rec& r) {
  r.begin("stand", kFloor);
  r.run(120, 8, cmd());
  r.end();

  r.begin("run", kFloor);
  r.run(80, 8, cmd(127));
  r.run(60, 8, cmd());
  r.run(60, 8, cmd(-127));
  r.run(60, 8, cmd(0, 127));
  r.run(60, 8, cmd(127, -127, 0, 30));
  r.run(60, 8, cmd(127, 0, 0, 0, 0, kRtcwButtonWalking));
  r.run(40, 8, cmd(64, 0, 0, 0, 0, kRtcwButtonWalking));
  r.end();

  // Sprint until the stamina is gone, run on tired, rest it back, sprint again.
  r.begin("sprint", Vec3f{-200, -900, 25});
  for (int i = 0; i < 40; ++i) {
    r.run(25, 16, cmd(127, 0, 0, 90, 0, kRtcwButtonSprint));
    r.run(25, 16, cmd(127, 0, 0, -90, 0, kRtcwButtonSprint));
  }
  r.run(200, 16, cmd());
  r.run(100, 16, cmd(127, 0, 0, 90, 0, kRtcwButtonSprint));
  r.run(60, 16, cmd(0, 127, 0, 90, 0, kRtcwButtonSprint));
  r.end();

  // Jumps: held, pressed again, from a run, backwards, while crouched.
  r.begin("jump", kFloor);
  r.run(20, 8, cmd());
  r.run(200, 8, cmd(0, 0, 127));
  for (int i = 0; i < 6; ++i) {
    r.run(30, 8, cmd(0, 0, 127));
    r.run(50, 8, cmd());
  }
  r.run(40, 8, cmd(127));
  r.run(100, 8, cmd(127, 0, 127));
  r.run(40, 8, cmd(-127, 0, 0, 180));
  r.run(100, 8, cmd(-127, 0, 127, 180));
  r.run(60, 8, cmd(0, 0, -127));
  r.run(60, 8, cmd(0, 0, 0));
  r.end();

  static const int kMsecs[4] = {8, 16, 33, 50};
  static const char* const kNames[4] = {"strafe8", "strafe16", "strafe33", "strafe50"};
  for (int i = 0; i < 4; ++i) {
    r.begin(kNames[i], Vec3f{-200, 600, 25});
    strafe_jump(r, 3000 / kMsecs[i], kMsecs[i]);
    r.end();
  }
}

void ground(Rec& r) {
  r.begin("stairs", Vec3f{180, 0, 25});
  r.run(160, 8, cmd(127));
  r.run(40, 8, cmd());
  r.run(160, 8, cmd(-127));
  r.end();
  r.begin("stairs_slow", Vec3f{180, 0, 25});
  r.run(300, 8, cmd(127, 0, 0, 0, 0, kRtcwButtonWalking));
  r.end();

  r.begin("ramps", Vec3f{180, 320, 25});
  r.run(120, 8, cmd(127));
  r.run(60, 8, cmd());
  r.run(120, 8, cmd(-127));
  r.end();
  r.begin("steep", Vec3f{180, 640, 25});
  r.run(160, 8, cmd(127));
  r.run(60, 8, cmd(127, 0, 127));
  r.end();

  r.begin("floors", Vec3f{600, -384, 25});
  for (int i = 0; i < 4; ++i) {
    r.run(80, 8, cmd(127, 0, 0, 0));
    r.run(40, 8, cmd(127, 0, 0, -90));
    r.run(80, 8, cmd(127, 0, 0, 180));
    r.run(40, 8, cmd(127, 0, 0, 90));
  }
  r.run(60, 8, cmd(127, 0, 127, 0));
  r.end();

  // Crouching: walking crouched, the tunnel, standing up under its roof and after it.
  r.begin("crouch", Vec3f{1200, 0, 25});
  r.run(30, 8, cmd(0, 0, -127));
  r.run(160, 8, cmd(127, 0, -127));
  r.run(60, 8, cmd(127));
  r.run(80, 8, cmd(127, 0, -127));
  r.run(60, 8, cmd(127));
  r.end();

  r.begin("falls", Vec3f{1792, 0, 537});
  r.run(60, 8, cmd());
  r.run(80, 8, cmd(127));
  r.run(200, 8, cmd());
  r.ps.origin[0] = 1700;
  r.ps.origin[2] = 900;
  r.run(200, 8, cmd());
  r.ps.origin[2] = 140;
  r.run(100, 8, cmd());
  r.end();

  r.begin("crate", Vec3f{1200, 544, 25});
  r.run(80, 8, cmd(127));
  r.run(80, 8, cmd(127, 0, 127));
  r.run(40, 8, cmd(0, 127));
  r.end();
}

void liquids(Rec& r) {
  r.begin("wade", Vec3f{-200, -500, 25});
  r.run(140, 8, cmd(127, 0, 0, 180));
  r.run(100, 8, cmd(127, 0, 0, 180, 60));
  r.run(80, 8, cmd(0, 0, 127, 180));
  r.run(120, 8, cmd(127, 0, 0, 0, -30));
  r.run(80, 8, cmd(127, 0, 127, 0));
  r.end();

  r.begin("swim_sprint", Vec3f{-500, -500, -60});
  r.run(120, 16, cmd(127, 0, 0, 90, 0, kRtcwButtonSprint));
  r.run(120, 16, cmd(127, 0, 0, -90, 20));
  r.end();

  r.begin("slime", Vec3f{-200, 256, 25});
  r.run(140, 8, cmd(127, 0, 0, 180));
  r.run(100, 8, cmd(127, 0, 0, 180, 60));
  r.run(80, 8, cmd(0, 0, 127, 180));
  r.run(160, 8, cmd(127, 0, 127, 0, -20));
  r.end();

  r.begin("lava", Vec3f{-200, 768, 25});
  r.run(140, 8, cmd(127, 0, 0, 180));
  r.run(80, 8, cmd(127, 0, 127, 0));
  r.end();
}

void ladder(Rec& r) {
  r.begin("ladder", Vec3f{1500, -384, 25});
  r.run(60, 8, cmd(127));
  r.run(200, 8, cmd(127, 0, 0, 0, -45));
  r.run(60, 8, cmd());
  r.run(100, 8, cmd(127, 0, 0, 0, 45));
  r.run(60, 8, cmd(127, 0, 0, 0, -60));
  r.run(40, 8, cmd(0, 0, 127));
  r.run(80, 8, cmd(0, 127));
  r.end();

  r.begin("ladder_top", Vec3f{1500, -384, 25});
  r.run(400, 8, cmd(127, 0, 0, 0, -45));
  r.run(80, 8, cmd(127));
  r.run(80, 8, cmd(-127, 0, 0, 0, 30));
  r.run(200, 8, cmd(127, 0, 0, 180, 60));
  r.end();

  r.begin("ladder_jump", Vec3f{1400, -384, 25});
  r.run(30, 8, cmd(127));
  r.run(80, 8, cmd(127, 0, 127));
  r.run(150, 8, cmd(127, 0, 0, 0, -30));
  r.run(60, 8, cmd(-127, 0, 127));
  r.end();
}

void leaning(Rec& r) {
  r.begin("lean", kFloor);
  r.run(80, 8, cmd(0, 0, 0, 0, 0, 0, kRtcwWeaponLeanLeft));
  r.run(60, 8, cmd());
  r.run(80, 8, cmd(0, 0, 0, 0, 0, 0, kRtcwWeaponLeanRight));
  r.run(40, 8, cmd(0, 0, 0, 0, 0, 0, kRtcwWeaponLeanLeft | kRtcwWeaponLeanRight));
  r.run(40, 8, cmd(0, 64, 0, 0, 0, 0, kRtcwWeaponLeanRight));
  r.run(40, 8, cmd(64, 0, 0, 0, 0, 0, kRtcwWeaponLeanRight));
  r.run(60, 8, cmd(0, 0, -127, 0, 0, 0, kRtcwWeaponLeanLeft));
  r.run(60, 8, cmd(0, 0, 0, 0, 0, kRtcwButtonAttack, kRtcwWeaponLeanLeft));
  r.run(60, 8, cmd());
  r.end();

  // Beside the pillar: the wall stops the lean short and holds it there, on either side.
  r.begin("lean_wall", Vec3f{995, 288, 25});
  r.run(20, 8, cmd(0, 0, 0, 90));
  r.run(80, 8, cmd(0, 0, 0, 90, 0, 0, kRtcwWeaponLeanRight));
  r.run(80, 8, cmd(0, 0, 0, 90, 0, 0, kRtcwWeaponLeanLeft));
  r.run(60, 8, cmd(0, 0, 0, 90, 0, 0, kRtcwWeaponLeanRight));
  r.run(60, 8, cmd(0, 0, 0, 90));
  r.ps.origin[0] = 1117;
  r.run(80, 8, cmd(0, 0, 0, 90, 0, 0, kRtcwWeaponLeanLeft));
  r.run(60, 8, cmd(0, 0, 0, 270, 0, 0, kRtcwWeaponLeanRight));
  r.end();
}

void weapons(Rec& r) {
  r.begin("pistol", kFloor);
  r.run(80, 16, cmd(0, 0, 0, 0, 0, 0, 0, kPistol));
  for (int i = 0; i < 12; ++i) {
    r.run(3, 16, cmd(0, 0, 0, 0, 0, kRtcwButtonAttack, 0, kPistol));
    r.run(12, 16, cmd(0, 0, 0, 0, 0, 0, 0, kPistol));
  }
  r.run(150, 16, cmd(0, 0, 0, 0, 0, 0, kRtcwWeaponReload, kPistol));
  r.end();

  r.begin("machinegun", kFloor);
  r.run(80, 16, cmd());
  r.run(150, 16, cmd(127, 0, 0, 0, 0, kRtcwButtonAttack));
  r.run(60, 16, cmd(0, 0, 0, 0, 0, kRtcwButtonAttack));
  r.run(150, 16, cmd(0, 0, 0, 0, 0, 0, kRtcwWeaponReload));
  r.run(60, 16, cmd(0, 0, 127, 0, 0, kRtcwButtonAttack));
  r.end();

  r.begin("switch", kFloor);
  r.run(60, 16, cmd());
  r.run(60, 16, cmd(0, 0, 0, 0, 0, 0, 0, kKnife));
  r.run(30, 16, cmd(0, 0, 0, 0, 0, kRtcwButtonAttack, 0, kKnife));
  r.run(60, 16, cmd(0, 0, 0, 0, 0, 0, 0, kPistol));
  r.run(10, 16, cmd(0, 0, 0, 0, 0, 0, 0, kMachineGun));
  r.run(10, 16, cmd(0, 0, 0, 0, 0, 0, 0, kPistol));
  r.run(60, 16, cmd(0, 0, 0, 0, 0, kRtcwButtonAttack, 0, kPistol));
  r.end();

  // A grenade held on its fuse, thrown; one held too long.
  r.begin("grenade", kFloor);
  r.run(60, 16, cmd(0, 0, 0, 0, 0, 0, 0, kGrenade));
  r.run(60, 16, cmd(0, 0, 0, 0, -20, kRtcwButtonAttack, 0, kGrenade));
  r.run(80, 16, cmd(0, 0, 0, 0, 0, 0, 0, kGrenade));
  r.run(300, 16, cmd(0, 0, 0, 0, 0, kRtcwButtonAttack, 0, kGrenade));
  r.run(60, 16, cmd(0, 0, 0, 0, 0, 0, 0, kGrenade));
  r.end();

  // The rotary gun: spun up, fired until hot, let cool.
  r.begin("rotary", kFloor);
  r.run(60, 16, cmd(0, 0, 0, 0, 0, 0, 0, kRotary));
  r.run(400, 16, cmd(0, 0, 0, 0, 0, kRtcwButtonAttack, 0, kRotary));
  r.run(200, 16, cmd(0, 0, 0, 0, 0, 0, 0, kRotary));
  r.run(60, 16, cmd(0, 0, 0, 0, 0, kRtcwButtonAttack, 0, kRotary));
  r.end();

  // Without clips: the server's setting fires straight from the carried ammo.
  r.begin("no_clips", kFloor);
  r.no_weapon_clips = true;
  r.run(60, 16, cmd());
  r.run(120, 16, cmd(0, 0, 0, 0, 0, kRtcwButtonAttack));
  r.end();
}

void states(Rec& r) {
  r.begin("dead", Vec3f{0, 0, 60});
  r.ps.stats[kRtcwStatHealth] = 0;
  r.ps.move_type = kRtcwMoveDead;
  r.ps.entity_flags |= kRtcwFlagDead;
  r.run(120, 8, cmd(127, 0, 127));
  r.end();

  r.begin("spectator", kFloor);
  r.ps.move_type = kRtcwMoveSpectator;
  r.run(80, 8, cmd(127, 0, 0, 0, -30));
  r.run(80, 8, cmd(0, 127, 127));
  r.run(80, 8, cmd(-127, 0, -127, 180));
  r.end();

  r.begin("noclip", kFloor);
  r.ps.move_type = kRtcwMoveNoclip;
  r.run(120, 8, cmd(127, 0, 0, 0, 45));
  r.run(60, 8, cmd(0, 0, 127));
  r.end();

  r.begin("freeze", kFloor);
  r.ps.move_type = kRtcwMoveFreeze;
  r.run(60, 8, cmd(127, 0, 127));
  r.ps.move_type = kRtcwMoveNormal;
  r.ps.move_flags |= kRtcwFlagIgnoreInput;
  r.run(60, 8, cmd(127, 0, 127, 0, 0, kRtcwButtonAttack));
  r.ps.move_flags &= ~kRtcwFlagIgnoreInput;
  r.run(60, 8, cmd(127));
  r.end();

  r.begin("talk", kFloor);
  r.run(60, 8, cmd(127, 0, 0, 0, 0, kRtcwButtonTalk));
  r.run(60, 8, cmd(0, 0, 0, 0, 0, kRtcwButtonGesture));
  r.end();

  // The cast's soldier: its own friction, no lean, kept to the ground going down the stairs.
  r.begin("cast", Vec3f{680, 0, 95});
  r.ps.ai_character = kSoldierCharacter;
  r.ps.friction = 0.733f;
  r.run(160, 8, cmd(-127, 0, 0, 0));
  r.run(60, 8, cmd(0, 0, 0, 0, 0, 0, kRtcwWeaponLeanLeft));
  r.run(80, 8, cmd(127, 0, 127));
  r.end();

  // Long commands cut into steps, then fixed steps.
  r.begin("long", kFloor);
  r.run(20, 120, cmd(127, 0, 0, 45));
  r.run(10, 250, cmd(127, 0, 127, 90));
  r.fixed_msec = 8;
  r.run(30, 50, cmd(127, 0, 0, 180));
  r.run(20, 33, cmd(127, 0, 127, 270));
  r.end();

  r.begin("stuck", Vec3f{1300, 544, 30});
  r.run(60, 8, cmd(127));
  r.end();
}

// A seeded walk: blocks of a held command over the whole course, each a fresh draw.
void random_walk(Rec& r, const char* name, uint32_t seed, int blocks) {
  core::Rng rng = core::make_rng(seed);
  r.begin(name, kFloor);
  for (int b = 0; b < blocks; ++b) {
    const auto pick = [&](int n) { return static_cast<int>(core::int_in(rng, 0, n - 1)); };
    const int wish[5] = {-127, -64, 0, 64, 127};
    const int forward = wish[pick(5)], right = wish[pick(5)];
    const int up = pick(4) == 0 ? 127 : (pick(6) == 0 ? -127 : 0);
    int buttons = 0, weapon_buttons = 0;
    if (pick(3) == 0) buttons |= kRtcwButtonSprint;
    if (pick(5) == 0) buttons |= kRtcwButtonAttack;
    if (pick(6) == 0) buttons |= kRtcwButtonWalking;
    if (pick(6) == 0) weapon_buttons |= pick(2) ? kRtcwWeaponLeanLeft : kRtcwWeaponLeanRight;
    if (pick(12) == 0) weapon_buttons |= kRtcwWeaponReload;
    const int weapons[3] = {kPistol, kMachineGun, kKnife};
    const int weapon = pick(8) == 0 ? weapons[pick(3)] : static_cast<int>(r.ps.weapon);
    const float yaw = static_cast<float>(pick(360)), pitch = static_cast<float>(pick(120) - 60);
    const int msec = 4 + pick(46);
    const int n = 4 + pick(40);
    r.run(n, msec, cmd(forward, right, up, yaw, pitch, buttons, weapon_buttons, weapon));
  }
  r.end();
}

}  // namespace

RtcwWorld RtcwMoveCourse::world(RtcwRelease release) {
  Side& side = sides[release == RtcwRelease::kSingle ? 0 : 1];
  side.tracer = tracer.get();
  side.capsule = release == RtcwRelease::kSingle;
  return {&side, course_trace, course_contents};
}

std::unique_ptr<RtcwMoveCourse> rtcw_move_course(std::string* error) {
  auto course = std::make_unique<RtcwMoveCourse>();
  std::vector<uint8_t> bytes;
  if (!br::write_brush_world(course_brushes(), &bytes, error, br::Family::v46)) return nullptr;
  if (!br::read_bsp(bytes, &course->map, error)) return nullptr;
  course->tracer = std::make_unique<br::BrushTracer>(course->map);
  course->tracer->set_held_contents(false);
  return course;
}

RtcwPlayerState rtcw_spawn_state(Vec3f origin) {
  RtcwPlayerState ps{};
  ps.command_time = 1000;
  ps.origin[0] = origin.x;
  ps.origin[1] = origin.y;
  ps.origin[2] = origin.z;
  ps.gravity = kRtcwDefaultGravity;
  ps.speed = kRtcwDefaultSpeed;
  ps.ground_entity = kRtcwEntityNone;
  ps.stats[kRtcwStatHealth] = 100;
  ps.stats[kRtcwStatMaxHealth] = 100;
  for (const int w : {kKnife, kPistol, kMachineGun, kGrenade, kRotary})
    ps.weapons[w / 32] |= 1 << (w % 32);
  ps.weapon = kMachineGun;
  ps.ammo[kPistol] = 96;
  ps.ammo_clip[kPistol] = 8;
  ps.ammo_clip[kMachineGun] = 32;
  ps.ammo[kGrenade] = 4;
  ps.ammo_clip[kGrenade] = 4;
  ps.ammo[kRotary] = 500;
  ps.ammo_clip[kRotary] = 500;
  ps.mins[0] = ps.mins[1] = -kRtcwBoxHalf;
  ps.mins[2] = kRtcwBoxLow;
  ps.maxs[0] = ps.maxs[1] = kRtcwBoxHalf;
  ps.maxs[2] = kRtcwBoxHigh;
  ps.view_height = static_cast<int32_t>(kRtcwViewStand);
  ps.crouch_view_height = kRtcwViewCrouch;
  ps.stand_view_height = kRtcwViewStand;
  ps.dead_view_height = kRtcwViewDead;
  ps.crouch_max_z = kRtcwBoxHigh - (kRtcwViewStand - kRtcwViewCrouch);
  ps.run_speed_scale = kRtcwRunSpeedScale;
  ps.sprint_speed_scale = kRtcwSprintSpeedScale;
  ps.crouch_speed_scale = kRtcwCrouchSpeedScale;
  ps.friction = 1;
  ps.sprint_time = kRtcwSprintFull;
  return ps;
}

RtcwMoveRules rtcw_move_rules(RtcwRelease release) {
  RtcwMoveRules rules;
  rules.release = release;
  if (release == RtcwRelease::kMulti) {
    rules.game_type = kRtcwGameObjective;
    rules.soldier_charge_ms = 20000;
    rules.engineer_charge_ms = 30000;
    rules.medic_charge_ms = 45000;
    rules.lieutenant_charge_ms = 40000;
  }
  return rules;
}

std::vector<std::string> rtcw_move_recording(const RtcwWorld& world, RtcwRelease release,
                                             RtcwMoveStepper stepper, int every) {
  std::vector<std::string> out;
  if (!stepper.step) return out;
  Rec r{world, rtcw_move_rules(release), stepper, every < 1 ? 1 : every, &out};
  walking(r);
  ground(r);
  liquids(r);
  ladder(r);
  leaning(r);
  weapons(r);
  states(r);
  random_walk(r, "walk1", 1, 60);
  random_walk(r, "walk2", 2, 60);
  random_walk(r, "walk3", 3, 60);
  return out;
}

}  // namespace ge::classic
