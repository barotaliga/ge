// The death camera (v_deathcam): the eye eased onto the player's head and riding it.
//
// ge:summary The death camera (v_deathcam): the eye eased onto your head, level or tumbling with it
// ge:keywords v_deathcam death-camera head gib ragdoll head-view angles_of_axes wears_figure
// ge:skill camera shooter
// ge:test tests/shooters_edge_death_view_test.cpp
#include "shooters_edge/client/death_view.hpp"

#include <algorithm>
#include <cmath>

#include "brush/map.hpp"
#include "core/libm/libm.hpp"
#include "shooters_edge/client/view.hpp"

namespace shooters_edge::client {

namespace {

namespace core = ge::core;
using core::Quat;
using core::Vec3;

constexpr double kDegRad = core::kPi / 180;
constexpr double kMostStepS = 0.1;  // a frame's step at most (a hitch, a paused game)

double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// The turn of an entity's angles (degrees, the map's), in the engine's frame.
Quat turn_of(const Placed& p) {
  return core::from_euler(engine_heading(p.angles.y), engine_pitch(p.angles.x),
                          p.angles.z * kDegRad);
}

// The view `view` holds as axes.
ge::camera::HeadAxes axes_of(const ge::render::FrameView& view) {
  const Quat q = core::from_euler(view.heading, view.pitch, view.roll);
  ge::camera::HeadAxes a;
  a.eye = {view.eye[0], view.eye[1], view.eye[2]};
  a.forward = core::rotate(q, {0, 0, 1});
  a.up = core::rotate(q, {0, 1, 0});
  return a;
}

}  // namespace

bool ragdoll_head(const Ragdolls& r, int entity, RagdollHead& out) {
  if (entity == 0) return false;
  for (const Ragdoll& b : r.bodies) {
    if (b.entity != entity || b.burst || b.shape == nullptr) continue;
    const int32_t bone = ge::ragdoll::head_bone(*b.shape, b.body, {0, 1, 0});
    if (bone < 0) return false;
    const ge::ragdoll::HeadPose h = ge::ragdoll::head_pose(b.body, bone);
    const ge::ragdoll::BoneFrame f = ge::ragdoll::bone_frame(b.body, bone);
    // Out of the face: the head's own girth toward its front, so the eye is not inside it.
    const double out_m = 1.1 * b.body.capsule[static_cast<size_t>(bone)];
    out.eye = {h.eye.x + f.front.x * out_m, h.eye.y + f.front.y * out_m,
               h.eye.z + f.front.z * out_m};
    out.turn = h.turn;
    out.centre = ge::ragdoll::centre_of(b.body);
    return true;
  }
  return false;
}

bool wears_figure(const WorldModels& m, const Placed& own) {
  return own.modelindex > 0 && static_cast<size_t>(own.modelindex) < m.kinds.size() &&
         ragdoll_shape_of(m.kinds[static_cast<size_t>(own.modelindex)].path) != nullptr;
}

void angles_of_axes(const Vec3& forward, const Vec3& up, double& heading, double& pitch,
                    double& roll) {
  heading = core::libm::atan2(forward.x, forward.z);
  pitch = core::libm::asin(std::clamp(forward.y, -1.0, 1.0));
  const Quat q0 = core::from_euler(heading, pitch, 0);
  const Vec3 right0 = core::rotate(q0, {1, 0, 0}), up0 = core::rotate(q0, {0, 1, 0});
  roll = core::libm::atan2(dot(up, right0), dot(up, up0));
}

bool death_view_draws_own(int mode, const DeathScene& s) {
  return mode != 0 && s.dead && s.own != nullptr && s.models != nullptr &&
         wears_figure(*s.models, *s.own);
}

void death_view(DeathView& d, int mode, const DeathScene& s, double t,
                ge::render::FrameView& view) {
  if (mode == 0 || !s.dead || s.entity <= 0) {
    d.active = false;
    return;
  }
  // The head this frame: his body's head bone, else his entity when it is a head.
  RagdollHead body;
  const bool on_body = s.ragdolls != nullptr && ragdoll_head(*s.ragdolls, s.entity, body);
  const bool on_head = !on_body && s.own != nullptr && s.models != nullptr &&
                       s.own->modelindex > 0 && !wears_figure(*s.models, *s.own);
  if (!on_body && !on_head) {  // nothing to ride yet: the classic view, or the last one given
    if (d.active && d.entity == s.entity) {
      double h = 0, p = 0, r = 0;
      angles_of_axes(d.last.forward, d.last.up, h, p, r);
      view.eye[0] = d.last.eye.x, view.eye[1] = d.last.eye.y, view.eye[2] = d.last.eye.z;
      view.heading = h, view.pitch = p, view.roll = r;
    }
    return;
  }
  if (!d.active || d.entity != s.entity || d.gib != on_head) {
    // Taken from where the view is now: the classic one, or the body's head that burst.
    const ge::camera::HeadAxes from = d.active && d.entity == s.entity ? d.last : axes_of(view);
    d.head = ge::camera::start_head_view(from.eye, from.forward, from.up);
    if (!d.active || d.entity != s.entity) d.died = from.eye;
    d.active = true;
    d.entity = s.entity;
    d.gib = on_head;
    d.born = on_head ? turn_of(*s.own) : Quat{0, 0, 0, 1};
    d.t = t;
    if (on_head) d.head_at = engine_point(s.own->origin);
    d.spin = {0, 0, 0};
    d.tumble = Quat{0, 0, 0, 1};
  }
  const double dt = std::clamp(t - d.t, 0.0, kMostStepS);
  d.t = t;
  Vec3 eye{0, 0, 0}, look_at = d.died;
  Quat turn{0, 0, 0, 1};
  if (on_body) {
    eye = body.eye;
    turn = body.turn;
    look_at = body.centre;
  } else {
    const Vec3 o = engine_point(s.own->origin);
    turn = ge::camera::turn_between(d.born, turn_of(*s.own));
    if (dt > 0) {  // its own tumble while it flies, dying away once it lies
      const Vec3 v{(o.x - d.head_at.x) / dt, (o.y - d.head_at.y) / dt, (o.z - d.head_at.z) / dt};
      const double speed = core::hypot3(v.x, v.y, v.z);
      const Vec3 roll_axis{v.z, 0, -v.x};  // up x its way: it rolls over along its flight
      const double flat = core::hypot(roll_axis.x, roll_axis.z);
      const double want = std::min(kHeadSpinMost, kHeadSpinPerMs * speed);
      const double now = core::hypot3(d.spin.x, d.spin.y, d.spin.z);
      if (speed > kHeadLyingMs && want > now && flat > 1e-9) {
        d.spin = {roll_axis.x / flat * want, 0.35 * want, roll_axis.z / flat * want};
      } else if (speed <= kHeadLyingMs) {
        const double keep = std::max(0.0, 1 - kHeadSpinStopPerS * dt);
        d.spin = {d.spin.x * keep, d.spin.y * keep, d.spin.z * keep};
      }
      const double w = core::hypot3(d.spin.x, d.spin.y, d.spin.z);
      if (w > 1e-9) {
        Quat step = core::from_axis_angle(d.spin.x / w, d.spin.y / w, d.spin.z / w, w * dt);
        Quat next = core::multiply(step, d.tumble);
        d.tumble = core::normalize(next);
      }
    }
    d.head_at = o;
    // Where its server turns it, its own angles; else its own tumble.
    const double w = std::fabs(turn.w);
    if (w > 0.99996) turn = d.tumble;  // under a degree: the server does not turn it
    const Vec3 over = core::rotate(turn, {0, kHeadEyeUnits * ge::brush::kUnitM, 0});
    eye = {o.x + over.x, o.y + over.y, o.z + over.z};
  }
  const ge::camera::HeadLook look = mode >= 2 ? ge::camera::kHeadTurns : ge::camera::kHeadUpright;
  ge::camera::HeadViewSettings set;
  set.near = 0.05;  // m: a body's centre this near its head keeps the look
  d.last = ge::camera::step_head_view(d.head, dt, look, eye, turn, look_at, {0, 1, 0}, set);
  double h = 0, p = 0, r = 0;
  angles_of_axes(d.last.forward, d.last.up, h, p, r);
  view.eye[0] = d.last.eye.x, view.eye[1] = d.last.eye.y, view.eye[2] = d.last.eye.z;
  view.heading = h, view.pitch = p, view.roll = r;
  view.near_m = std::min(view.near_m, 0.02);  // the floor a head lies on stays out of the lens
}

}  // namespace shooters_edge::client
