// Quake II's view as its server works it out (q2_view.hpp).
//
// ge:summary Quake II's view by the server: bob, run tilt, blow and fall kicks, the view offset
// ge:keywords q2 view bob kick-angles view-offset step_q2_view
// ge:skill classic shooter camera
// ge:test tests/classic_q2_view_test.cpp
#include "shooters_edge/games/q2/defs/q2_view.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"

namespace ge::classic {

using namespace ge::shooter;  // the kit this reads, by its own names

namespace {

constexpr float kKickTime = 0.5f, kFallTime = 0.3f;
constexpr float kBobMost = 6;  // units of lift
constexpr float kKickMost = 50, kKickShare = 0.3f;

}  // namespace

void q2_view_blow(Q2ViewState& st, int points, int push, Vec3f to_source) {
  if (points <= 0 && push <= 0) return;
  st.blow_count += std::max(points, 0);
  st.blow_push += std::abs(push);
  if (length(to_source) > 0) st.blow_way = to_source;
}

void q2_view_hard_kick(Q2ViewState& st, float pitch, float roll) {
  st.kick_pitch = pitch;
  st.kick_roll = roll;
  st.kick_left = kKickTime;
}

void q2_view_fall(Q2ViewState& st, float severity) {
  if (severity < 15) return;
  st.fall_value = std::min(severity * 0.5f, 40.0f);
  st.fall_left = kFallTime;
}

namespace {

// The stride's swing for a frame: how far through a step the bob is (0 at a footfall, 1
// between), the run's speed over the ground, and which foot.
struct Swing {
  float share, speed;
  bool odd;
  float flip() const { return odd ? -1.0f : 1.0f; }
};

// The frame's blows become a kick when they pushed and he lives: toward the roll and the pitch
// by where the blow came from.
void take_blows(Q2ViewState& st, const Q2ViewIn& in, const ViewAxes& ax) {
  const bool kicked = st.blow_count > 0 && st.blow_push > 0 && !in.dead && in.health > 0;
  if (kicked) {
    const float least = static_cast<float>(std::max(st.blow_count, 10)) * 0.5f;
    const float asked = static_cast<float>(st.blow_push) * 100 / in.health;
    const float kick = std::min(std::max(asked, least), kKickMost);
    Vec3f way = st.blow_way;
    normalize(way);
    st.kick_roll = kick * dot(way, ax.right) * kKickShare;
    st.kick_pitch = -kick * dot(way, ax.forward) * kKickShare;
    st.kick_left = kKickTime;
  }
  st.blow_count = st.blow_push = 0;
  st.blow_way = {};
}

Swing stride(Q2ViewState& st, const Q2ViewIn& in) {
  Swing swing{};
  swing.speed = root_of(in.velocity.x * in.velocity.x + in.velocity.y * in.velocity.y);
  step_q2_stride(st.bob_time, st.bob_step, swing.speed, in.on_ground, in.ducked);
  const float clock = in.ducked ? st.bob_time * 4 : st.bob_time;
  swing.odd = (static_cast<int>(clock) & 1) != 0;
  swing.share = static_cast<float>(
      std::fabs(core::libm::sin(static_cast<double>(clock) * 3.14159265358979323846)));
  return swing;
}

// The view's angles off the aim: the shot's, the blow's, the fall's, the run's and the bob's.
Vec3f kick_angles(const Q2ViewState& st, const Q2ViewSettings& set, const Q2ViewIn& in,
                  const ViewAxes& ax, const Swing& swing) {
  Vec3f kick = st.weapon_angles;
  if (st.kick_left > 0) {
    const float left = st.kick_left / kKickTime;
    kick.x += st.kick_pitch * left;
    kick.z += st.kick_roll * left;
  }
  if (st.fall_left > 0) kick.x += st.fall_value * (st.fall_left / kFallTime);
  kick.x += dot(in.velocity, ax.forward) * set.run_pitch;
  kick.z += dot(in.velocity, ax.right) * set.run_roll;
  const float duck = in.ducked ? 6.0f : 1.0f;
  kick.x += swing.share * set.bob_pitch * swing.speed * duck;
  kick.z += swing.flip() * swing.share * set.bob_roll * swing.speed * duck;
  return kick;
}

// How far the view turned since the last frame, the short way round and 45 degrees at most:
// the gun hangs behind by a share of it.
Vec3f gun_lag(Q2ViewState& st, Vec3f view) {
  const Vec3f last = st.have_last ? st.last_view : view;
  Vec3f lag;
  for (int axis = 0; axis < 3; ++axis) {
    float turned = last[axis] - view[axis];
    if (turned > 180) turned -= 360;
    if (turned < -180) turned += 360;
    lag[axis] = std::clamp(turned, -45.0f, 45.0f);
  }
  st.last_view = view;
  st.have_last = true;
  return lag;
}

// The eye: the view height, the fall's dip, the bob's lift, the shot's push, kept inside the
// player's box.
Vec3f eye_offset(const Q2ViewState& st, const Q2ViewSettings& set, const Q2ViewIn& in,
                 const Swing& swing) {
  Vec3f eye{0, 0, in.view_height};
  if (st.fall_left > 0) eye.z -= st.fall_value * (st.fall_left / kFallTime) * 0.4f;
  eye.z += std::min(swing.share * swing.speed * set.bob_up, kBobMost);
  eye = eye + st.weapon_origin;
  const Vec3f low{-14, -14, -22}, high{14, 14, 30};
  for (int axis = 0; axis < 3; ++axis) eye[axis] = std::clamp(eye[axis], low[axis], high[axis]);
  return eye;
}

// A fading effect's time run down by a frame; a rounding's crumb is no frame. True when over.
bool fade(float& left) {
  if (left > 0) left = std::max(left - kQ2ViewFrame, 0.0f);
  if (left < 1e-4f) left = 0;
  return left <= 0;
}

}  // namespace

Q2View step_q2_view(Q2ViewState& st, const Q2ViewSettings& given, const Q2ViewIn& in) {
  Q2ViewSettings set = given;
  if (in.own_walk) set.bob_up = set.bob_pitch = set.bob_roll = set.run_pitch = set.run_roll = 0;
  const ViewAxes ax = angle_vectors(in.view_angles);
  take_blows(st, in, ax);
  const Swing swing = stride(st, in);

  Q2View out;
  if (!in.dead) out.kick = kick_angles(st, set, in, ax, swing);
  // The gun: the stride's sway, the lag behind a turn, the developer's shift.
  const float sway = in.own_gun_walk ? 0.0f : swing.share * swing.speed;
  const Vec3f lag = gun_lag(st, in.view_angles);
  out.gun_angles =
      Vec3f{sway * 0.005f, sway * 0.01f * swing.flip(), sway * 0.005f * swing.flip()} + lag * 0.2f;
  out.gun_angles.z += lag.y * 0.1f;  // a turn of the yaw leans the gun as well
  out.gun_offset = ax.forward * set.gun_y + ax.right * set.gun_x - ax.up * set.gun_z;
  out.offset = eye_offset(st, set, in, swing);

  // Time on: the kicks fade, the shot is spent.
  if (fade(st.kick_left)) st.kick_pitch = st.kick_roll = 0;
  if (fade(st.fall_left)) st.fall_value = 0;
  st.weapon_angles = st.weapon_origin = {};
  return out;
}

}  // namespace ge::classic
