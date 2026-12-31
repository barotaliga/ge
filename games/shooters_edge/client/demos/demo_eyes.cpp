// The classic view of a recording or a game joined (demo_eyes.hpp).
//
// ge:summary The classic bob, strafe roll and damage kick on a demo's or a joined server's eye
// ge:keywords demo_eyes_view demo_eyes_drawn ground-trace demo_eyes_kick
// ge:skill camera shooter
// ge:test tests/shooters_edge_demo_eyes_test.cpp
#include "shooters_edge/client/demos/demo_eyes.hpp"

#include <algorithm>
#include <cmath>

#include "core/math.hpp"

#include "bsp/map.hpp"
#include "camera/pose.hpp"
#include "camera/to_view.hpp"
#include "shooter/hull.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/view/view.hpp"

namespace shooters_edge::client {

namespace {

constexpr double kDeg = 3.14159265358979323846 / 180;
constexpr double kGibEyeUnits = 8;  // the eye over the origin gibbed, units

// The player the eye rides in `s`: present, never the intermission's view. -1: none.
int rider(const DemoState& s) {
  if (s.intermission) return -1;
  if (s.format == DemoFormat::single)
    return s.view_entity >= 0 && static_cast<size_t>(s.view_entity) < s.entities.size()
               ? s.view_entity
               : -1;
  return s.player >= 0 && static_cast<size_t>(s.player) < s.players.size() &&
                 s.players[static_cast<size_t>(s.player)].present
             ? s.player
             : -1;
}

sh::Vec3f feet_of(const DemoState& s) {
  sh::Vec3f f = s.eye;
  f.z += ge::shooter::kPlayerMins.z - s.view_height;
  return f;
}

// The player's box on a floor: traced `kGroundProbe` units down through the player hull.
bool on_floor(const sh::BrushModel& world, sh::Vec3f origin) {
  const sh::Hull& hull = world.hulls[1];
  if (hull.nodes == nullptr || hull.planes == nullptr) return false;
  const sh::HullTrace tr =
      sh::trace_hull(hull, origin, {origin.x, origin.y, origin.z - kGroundProbe});
  return !tr.startsolid && tr.fraction < 1 && tr.plane.normal.z >= kFloorNormal;
}

// Whether the feet, now at `at` (m), were put there since the last look: a teleport, a new life.
bool eyes_put(DemoEyes& e, const ge::camera::Vec3& at, double dt) {
  const ge::camera::Vec3 off{at.x - e.jolt_at.x, at.y - e.jolt_at.y, at.z - e.jolt_at.z};
  const double moved = ge::core::hypot3(off.x, off.y, off.z);
  e.jolt_at = at;
  return moved > kEyeSnapUnits * ge::bsp::kUnitM && moved > kMostRunMps * dt;
}

// v_jolt on eyes that are no player's of the list: a third-generation game sends the watched
// player's state alone, and its reader works out the whole view (his stride, tilts and kicks).
void jolt_own_state(const DemoState& drawn, const DemoState& read, DemoEyes& e, double clock_s,
                    ge::render::FrameView& v) {
  if (e.view != nullptr) {
    e.jolt.scale = e.view->jolt.scale;
    e.jolt.blows = e.view->jolt.blows;
  }
  const bool cut = e.jolt_clock < 0 || clock_s < e.jolt_clock || drawn.levels != e.levels ||
                   drawn.player != e.player;
  const double dt = cut ? 0 : std::min(clock_s - e.jolt_clock, kMostEyesStep);
  e.jolt_clock = clock_s;
  e.levels = drawn.levels;
  e.player = drawn.player;
  ge::camera::Pose pose;
  pose.eye = {v.eye[0], v.eye[1], v.eye[2]};
  pose.yaw = v.heading;
  pose.pitch = v.pitch;
  pose.roll = v.roll;
  pose.fov_y = v.fov_y, pose.near_m = v.near_m;  // the player's lens, kept as it is
  const ge::camera::Vec3 at = engine_point(feet_of(drawn));
  if (cut)
    skip_knocks(e.jolt, read.knocks);
  else
    knocks_on(e.jolt, read.knocks, pose.yaw);
  const bool own = !drawn.intermission && drawn.stats[kStatHealth] > 0 && !(e.behind > 0);
  jolt_view(e.jolt, own, cut || eyes_put(e, at, dt), dt, pose);
  ge::camera::to_frame_view(pose, v);
}

}  // namespace

void demo_eyes_kick(const DemoState& read, DemoEyes& e, double dt) {
  if (read.kicks_taken < e.kicks_seen) e.kicks_seen = read.kicks_taken;  // the demo opened again
  if (read.kicks_taken != e.kicks_seen) e.kick_to = -static_cast<float>(read.last_kick);
  e.kicks_seen = read.kicks_taken;
  const float rate = e.kick_to == 0 ? kKickBack : e.kick_to < -2 ? kKickOutBig : kKickOutSmall;
  const float step = rate * static_cast<float>(dt);
  if (e.kick > e.kick_to) {
    e.kick = std::max(e.kick - step, e.kick_to);
  } else {
    e.kick = std::min(e.kick + step, e.kick_to);
  }
  if (e.kick == e.kick_to) e.kick_to = 0;
}

bool demo_eyes_drawn(const DemoState& s) { return rider(s) >= 0; }

ge::render::FrameView demo_eyes_view(const DemoState& drawn, const DemoState& read, DemoEyes& e,
                                     const ge::camera::FirstPersonRow& row_in,
                                     const sh::BrushModel* world, const DemoBody& body,
                                     double fov_y, double clock_s, double time_s) {
  if (!demo_eyes_drawn(drawn)) {
    e.clock = -1;  // the next one drawn starts over
    ge::render::FrameView v =
        demo_view(drawn, fov_y, time_s, e.view_kick == nullptr || *e.view_kick);
    if (drawn.intermission && e.view != nullptr)  // its idle sway, as on a map played here
      intermission_sway(*e.view, drawn.time, v.pitch, v.heading, v.roll);
    if (third_generation(drawn.format)) jolt_own_state(drawn, read, e, clock_s, v);
    demo_view_behind(drawn, e.behind, world, v, e.side, e.up);
    demo_view_locked(drawn, e, v);
    return v;
  }
  // A seek back, a new level or another player: the rig and the estimate start over.
  const bool cut = e.clock < 0 || clock_s < e.clock || drawn.levels != e.levels ||
                   drawn.player != e.player || read.frames < e.frames_seen;
  if (cut) {
    const ViewState* view = e.view;
    const bool* view_kick = e.view_kick;
    const float behind = e.behind, side = e.side, up = e.up;
    const bool lock_pos = e.lock_pos;
    const double jolt_scale = e.jolt.scale;
    e = DemoEyes{};
    e.jolt.scale = jolt_scale;
    skip_knocks(e.jolt, read.knocks);
    e.view = view;
    e.view_kick = view_kick;
    e.behind = behind;
    e.side = side;
    e.up = up;
    e.lock_pos = lock_pos;
    e.kicks_seen = read.kicks_taken;
    e.levels = drawn.levels;
    e.player = drawn.player;
    e.blows_seen = read.blows_taken;  // what was taken before is not shown
  }
  if (e.view != nullptr) {
    e.jolt.scale = e.view->jolt.scale;
    e.jolt.blows = e.view->jolt.blows;
  }
  const double dt = cut ? 0 : std::min(clock_s - e.clock, kMostEyesStep);
  e.clock = clock_s;

  // The velocity off the frames read, and the blows a frame read carried, once each.
  const bool fresh = read.frames != e.frames_seen;
  e.frames_seen = read.frames;
  ge::camera::Subject s;
  if (fresh && rider(read) >= 0) {
    const sh::Vec3f f = feet_of(read);
    if (e.feet_time >= 0 && read.time > e.feet_time) {
      const sh::Vec3f d = f - e.feet;
      const float span = static_cast<float>(read.time - e.feet_time);
      e.velocity = d.x * d.x + d.y * d.y + d.z * d.z > kMostStepUnits * kMostStepUnits
                       ? sh::Vec3f{}
                       : d * (1.0f / span);
    }
    if (read.time != e.feet_time) {
      e.feet = f;
      e.feet_time = read.time;
    }
  }
  const sh::Vec3f velocity = body.known            ? body.velocity
                             : drawn.velocity_read ? drawn.velocity
                                                   : e.velocity;
  const sh::Vec3f feet = feet_of(drawn);
  sh::Vec3f origin = feet;
  origin.z -= ge::shooter::kPlayerMins.z;
  s.pos = engine_point(feet);
  s.vel = engine_point(velocity);
  s.grounded = body.known         ? body.on_ground
               : world != nullptr ? on_floor(*world, origin)
                                  : velocity.z == 0;
  s.look_yaw = engine_heading(drawn.angles.y);
  s.look_pitch = engine_pitch(drawn.angles.x);
  s.heading = s.look_yaw;

  ge::camera::FirstPersonRow row = row_in;
  // Quake II's server sends its own bob, tilts and kicks (its kick angles, laid on below) and its
  // own eye height, and a third-generation game's module works out its own the same way from the
  // player's state: the rig adds what a map of it played here adds (the idle sway, the landing dip,
  // v_viewheight's lift), as present.cpp does for its rules' view.
  const bool own_motion = drawn.format == DemoFormat::q2 || third_generation(drawn.format);
  if (own_motion) row.bob = row.roll_angle = row.kick_pitch = row.kick_roll = 0;
  if (jolting(e.jolt)) row.kick_pitch = row.kick_roll = 0;  // v_jolt tips the head in its place
  // The stride view (v_stride) walks the eye in place of the rig's bob and strafe roll.
  const bool striding = e.view != nullptr && e.view->stride.view && !own_motion;
  if (striding) row.bob = row.roll_angle = 0;
  const DemoEntity* me = drawn.format == DemoFormat::single
                             ? nullptr
                             : &drawn.players[static_cast<size_t>(drawn.player)];
  const bool gib = me != nullptr && me->gib;
  const bool dead = me != nullptr ? me->dead && !gib : drawn.stats[kStatHealth] <= 0;
  const double over = own_motion ? drawn.view_height
                      : gib      ? kGibEyeUnits
                      : dead     ? kDeadEyeUnits
                                 : drawn.view_height;
  row.eye_stand_m = row.eye_crouch_m = (over - ge::shooter::kPlayerMins.z) * ge::bsp::kUnitM;
  if (e.view != nullptr && e.view->viewheight_m > 0 && !gib && !dead && !own_motion)  // v_eyeheight
    row.eye_stand_m = e.view->viewheight_m;

  if (read.blows_taken < e.blows_seen) e.blows_seen = read.blows_taken;  // the demo opened again
  const int64_t unseen =
      std::min<int64_t>(read.blows_taken - e.blows_seen, static_cast<int64_t>(read.blows.size()));
  e.blows_seen = read.blows_taken;
  for (size_t k = read.blows.size() - static_cast<size_t>(unseen); k < read.blows.size(); k++) {
    const DemoBlow& b = read.blows[k];
    const ge::camera::Vec3 to = engine_point(origin), from = engine_point(b.from);
    ge::camera::Vec3 dir{to.x - from.x, to.y - from.y, to.z - from.z};
    const double len = ge::core::hypot3(dir.x, dir.y, dir.z);
    if (len > 0) dir = {dir.x / len, dir.y / len, dir.z / len};
    ge::camera::add_moment(s, ge::camera::Moment::hit,
                           std::max(kKickCountMin, 0.5 * b.armor + 0.5 * b.blood), dir);
    if (blow_has_place(b.from, world))
      blow_on(e.jolt, origin - b.from, b.armor + b.blood, s.look_yaw);
  }
  if (cut) ge::camera::add_moment(s, ge::camera::Moment::teleport, 0);
  knocks_on(e.jolt, read.knocks, s.look_yaw);
  if (s.grounded && !e.was_grounded) {
    const double fall_mps = -static_cast<double>(e.fall_speed) * ge::bsp::kUnitM;
    ge::camera::add_moment(s, ge::camera::Moment::landing, fall_mps);
    if (!own_motion) ge::camera::jolt_landing(e.jolt.row, e.jolt.state, fall_mps);  // told above
  }
  e.was_grounded = s.grounded;
  e.fall_speed = velocity.z;

  ge::camera::Pose pose =
      ge::camera::frame_first_person(row, s, e.eyes, dt, e.view != nullptr ? e.view->motion : 1.0);
  if (e.view != nullptr && !own_motion)
    stride_pose(e.view->stride, e.stride_clock, velocity, drawn.angles, s.grounded,
                striding && !dead && !gib, dt, e.view->motion, pose);
  demo_eyes_kick(read, e, dt);
  if (e.view != nullptr && e.view->gun_kick &&
      e.kick != 0) {  // along the view by the kick, pitched up by half of it
    const ge::camera::Vec3 f = ge::camera::look_forward(pose.yaw, pose.pitch);
    const double k = e.kick * ge::bsp::kUnitM;
    pose.eye = {pose.eye.x + k * f.x, pose.eye.y + k * f.y, pose.eye.z + k * f.z};
    pose.pitch -= 0.5 * e.kick * kDeg;
  }
  // Quake II's weapons on other rules (classic remix): Quake II's kick, read off the hand's frames.
  if (drawn.format != DemoFormat::q2) {
    const int view = read.stats[kStatWeapon];
    const std::string_view model = view > 0 && static_cast<size_t>(view) < read.models.size()
                                       ? std::string_view(read.models[static_cast<size_t>(view)])
                                       : std::string_view{};
    const auto slot = static_cast<size_t>(read.player);
    const int frame = read.format == DemoFormat::single ? read.weapon_frame
                      : read.player >= 0 && slot < read.players.size()
                          ? read.players[slot].weapon_frame
                          : 0;
    const sh::ViewAxes ax = sh::angle_vectors(drawn.angles);
    const float forward[3] = {ax.forward.x, ax.forward.y, ax.forward.z};
    bool deathmatch = true;  // a server that says otherwise climbs the machinegun
    for (const auto& [key, value] : read.serverinfo)
      if (key == "deathmatch") deathmatch = value != "0";
    const ArmsKickAt k = arms_kick_step(e.arms_kick, model, frame, clock_s, forward, deathmatch,
                                        static_cast<uint32_t>(read.player + 1));
    const ge::camera::Vec3 o = engine_point({0, 0, 0}),
                           d = engine_point({k.origin[0], k.origin[1], k.origin[2]});
    pose.eye = {pose.eye.x + d.x - o.x, pose.eye.y + d.y - o.y, pose.eye.z + d.z - o.z};
    if (e.view_kick == nullptr || *e.view_kick) {  // cl_kickangles 0: the angles left out
      pose.pitch -= k.angles[0] * kDeg;
      pose.yaw -= k.angles[1] * kDeg;
      pose.roll += k.angles[2] * kDeg;
    }
  }
  if (own_motion && (e.view_kick == nullptr || *e.view_kick)) {  // the game's kick (cl_kickangles)
    const sh::Vec3f k = drawn.kick, a = drawn.angles;
    pose.yaw += engine_heading(a.y + k.y) - engine_heading(a.y);
    pose.pitch += engine_pitch(a.x + k.x) - engine_pitch(a.x);
    pose.roll += k.z * kDeg;
  }
  // What blasts, blows and hard landings do to his head (v_jolt), seen from his own eyes.
  const bool put = eyes_put(e, s.pos, dt);
  jolt_view(e.jolt, !dead && !gib && !drawn.intermission && !(e.behind > 0), cut || put, dt, pose);
  // His own body (v_body): the eye onto the figure's head, which bends on its neck as he looks
  // down; the figure drawn below the neck. Alive, in first person, out of an intermission.
  e.body = {};
  if (e.view != nullptr && e.view->body && !dead && !gib && !drawn.intermission && !(e.behind > 0))
    e.body = place_own_body(e.view->body_build, pose);
  if (e.view != nullptr && !dead && !gib && !drawn.intermission) {  // the breathing head (v_breath)
    const sh::Vec3f eye{origin.x, origin.y, origin.z + static_cast<float>(over)};
    breathe(e.breathing, e.view->breath * e.view->motion, ge::core::hypot(velocity.x, velocity.y),
            s.grounded, velocity.z, eye_under_liquid(world, eye), dt, pose);  // held under water
  }
  if ((dead || gib) && !own_motion) pose.roll = kDeadRollDeg * kDeg;  // lying on the floor
  ge::render::FrameView view;
  ge::camera::to_frame_view(pose, view);
  view.fov_y = fov_y;
  view.time_s = time_s;
  demo_view_behind(drawn, e.behind, world, view, e.side, e.up);
  demo_view_locked(drawn, e, view);
  return view;
}

void demo_view_locked(const DemoState& s, DemoEyes& e, ge::render::FrameView& view) {
  if (!e.lock_pos || !(e.behind > 0) || s.intermission || s.format == DemoFormat::single) {
    e.locked = false;
    return;
  }
  if (!e.locked) {
    for (int k = 0; k < 3; k++) e.locked_at[k] = view.eye[k];
    e.locked = true;
  }
  const ge::camera::Vec3 at{e.locked_at[0], e.locked_at[1], e.locked_at[2]};
  const ge::camera::Pose pose =
      ge::camera::aim_pose(at, engine_point(s.eye), 0, view.fov_y, view.near_m);
  ge::camera::to_frame_view(pose, view);
}

void demo_view_behind(const DemoState& s, float units, const sh::BrushModel* world,
                      ge::render::FrameView& view, float side, float up) {
  if (!(units > 0) || s.intermission || s.format == DemoFormat::single || s.player < 0 ||
      static_cast<size_t>(s.player) >= s.players.size() ||
      !s.players[static_cast<size_t>(s.player)].present)
    return;
  // The way the player looks, in map units (yaw counter-clockwise from +x, pitch down positive).
  const double yaw = s.angles.y * kDeg, pitch = s.angles.x * kDeg;
  const sh::Vec3f back{static_cast<float>(-std::cos(pitch) * std::cos(yaw)),
                       static_cast<float>(-std::cos(pitch) * std::sin(yaw)),
                       static_cast<float>(std::sin(pitch))};
  sh::Vec3f from = s.eye;
  float reach = units;
  if (up > 0) {  // raised first, short of a ceiling
    float lift = up;
    if (world != nullptr && world->hulls[0].nodes != nullptr && world->hulls[0].planes != nullptr) {
      const sh::HullTrace tr =
          sh::trace_hull(world->hulls[0], from, from + sh::Vec3f{0, 0, up + kBehindWallGap});
      if (tr.fraction < 1)
        lift = std::max(0.0f, tr.fraction * (up + kBehindWallGap) - kBehindWallGap);
    }
    from.z += lift;
  }
  if (world != nullptr) {
    const sh::Hull& hull = world->hulls[0];
    if (hull.nodes != nullptr && hull.planes != nullptr) {
      const sh::HullTrace tr = sh::trace_hull(hull, from, from + back * (units + kBehindWallGap));
      if (!tr.startsolid && tr.fraction < 1)
        reach = std::max(0.0f, tr.fraction * (units + kBehindWallGap) - kBehindWallGap);
    }
  }
  // The view's level right is (sin yaw, -cos yaw) in the map's plan whatever the pitch: a step
  // left is its negative.
  const sh::Vec3f left{static_cast<float>(-std::sin(yaw)), static_cast<float>(std::cos(yaw)), 0};
  const ge::camera::Vec3 at = engine_point(from + back * reach + left * side);
  const ge::camera::Vec3 eye = engine_point(s.eye);
  // The rig's bob and roll ride along: the camera keeps its offset from the eye it was given.
  view.eye[0] += at.x - eye.x;
  view.eye[1] += at.y - eye.y;
  view.eye[2] += at.z - eye.z;
}

}  // namespace shooters_edge::client
