// THE CAMERAS OF A MONSTER'S ATTACK FILM (the `se-monster-fx` and `se-q2-monster-fx` labs with
// `--film=1`): one close on the monster while it winds up and lets go, one beside the place its
// shot lands, so both ends of the attack fill the picture, and the place a player is stood so there
// is a wall a little behind him for a shot to land on. Everything here is a function of the map and
// the places handed in, so two builds film the same attack from the same spots.
//
// ge:summary Lab helper: where a monster's attack is filmed from, close on it and at its landing
// ge:keywords attack film camera close-up landing monster lab before-and-after beside_camera
// ge:keywords film_cut wall_behind frame-cost
// ge:skill labs shooter
#pragma once

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "camera/pose.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "lab/lab.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/view/view.hpp"

namespace shooters_edge::attack_film {

namespace sh = ge::shooter;

inline constexpr double kPi = 3.14159265358979;
inline constexpr double kFps = 30;
inline constexpr double kLeadS = 1.3;  // filmed before the attack lets go

// Whether the straight line between two points (map units) is in the open.
using Clear = std::function<bool(sh::Vec3f, sh::Vec3f)>;

inline ge::camera::Pose look_from(sh::Vec3f from, sh::Vec3f at, double fov) {
  const double ex = at.x - from.x, ey = at.y - from.y, ez = at.z - from.z;
  ge::camera::Pose pose;
  pose.eye = client::engine_point(from);
  pose.yaw = client::engine_heading(static_cast<float>(ge::core::libm::atan2(ey, ex) * 180 / kPi));
  pose.pitch = client::engine_pitch(
      static_cast<float>(-ge::core::libm::atan2(ez, std::sqrt(ex * ex + ey * ey)) * 180 / kPi));
  pose.fov_y = fov;
  return pose;
}

// A camera `far` units off `at`, turned `turn` degrees off the way `from` .. `to` runs (90: square
// to it), on the first side and at the first distance with room round it and `at`, and `also` where
// it can be, in plain view, and nobody who stands at `body` (map units) between them.
inline ge::camera::Pose beside_camera(const Clear& clear, sh::Vec3f from, sh::Vec3f to,
                                      sh::Vec3f at, sh::Vec3f also, float far, float turn, float up,
                                      double fov, const sh::Vec3f* body = nullptr) {
  const auto hidden = [&](sh::Vec3f c) {  // seen from above: how near him the look at it passes
    if (body == nullptr) return false;
    const float x = c.x - at.x, y = c.y - at.y, bx = body->x - at.x, by = body->y - at.y;
    const float k = std::clamp((bx * x + by * y) / std::max(x * x + y * y, 1.f), 0.f, 1.f);
    const double off = ge::core::hypot(bx - k * x, by - k * y);
    return off < std::min(30.0, 0.9 * ge::core::hypot(bx, by));
  };
  const double way = ge::core::libm::atan2(to.y - from.y, to.x - from.x);
  for (const bool both : {true, false})
    for (const float share : {1.f, 0.85f, 0.7f, 1.2f})
      for (const float off : {0.f, -20.f, 20.f, -40.f, 40.f, -60.f, 60.f})
        for (const float side : {1.f, -1.f})
          for (const float rise : {up, up + 24, up * 0.3f}) {
            const double a = way + side * (turn + off) * kPi / 180;
            const sh::Vec3f c = {at.x + float(ge::core::libm::cos(a)) * far * share,
                                 at.y + float(ge::core::libm::sin(a)) * far * share, at.z + rise};
            bool room = clear(c, at) && (!both || clear(c, also));
            constexpr float kRoom = 10;
            for (const sh::Vec3f d :
                 {sh::Vec3f{kRoom, 0, 0}, sh::Vec3f{-kRoom, 0, 0}, sh::Vec3f{0, kRoom, 0},
                  sh::Vec3f{0, -kRoom, 0}, sh::Vec3f{0, 0, kRoom}, sh::Vec3f{0, 0, -kRoom}})
              room = room && clear(c, c + d);
            if (room && !hidden(c)) return look_from(c, at, fov);
          }
  return look_from(from + sh::Vec3f{0, 0, 24}, at, fov);
}

// The close camera turned after the monster as it moves, eased, kept at the height it was aimed at.
struct Follow {
  double at[3] = {0, 0, 0};
  bool begun = false;
};
inline ge::camera::Pose followed(Follow& f, ge::camera::Pose pose, sh::Vec3f body, double dt) {
  const ge::camera::Vec3 to = client::engine_point(body);
  const double now[3] = {to.x, to.y, to.z};
  const double ease = f.begun ? 1 - ge::core::libm::exp(-dt / 0.18) : 1;
  for (int k = 0; k < 3; ++k) f.at[k] += (now[k] - f.at[k]) * ease;
  f.begun = true;
  const double x = f.at[0] - pose.eye.x, z = f.at[2] - pose.eye.z;
  const double off = std::sqrt(x * x + z * z);
  if (off < 0.8) return pose;  // over or under it: as it was
  return ge::camera::aim_pose(pose.eye, {f.at[0], f.at[1], f.at[2]}, 0, pose.fov_y, pose.near_m);
}

// Which way the film looks `since` s after the attack let go: at the landing from a little before
// the shot gets there (`lands` s after it left) until `back` s after it has, else at the monster.
inline bool at_landing(double since, double lands, double back) {
  return since > std::max(0.3, lands - 0.5) && since < lands + back;
}

// How long after the attack let go the film runs: at least `seconds`, and past the landing.
inline double runs_for(double seconds, double lands, double back) {
  return std::max(seconds, lands + back + 0.6);
}

// What the film's frames cost: the wall time from each picture's drawing to its pixels read back
// (the CPU's share and a software GPU's), the mean frame and the slowest tenth. The mean, not
// the middle: every other frame is a cheap one, and the middle falls now on one side, now on the
// other.
struct Cost {
  using Clock = std::chrono::steady_clock;
  std::vector<double> ms;
  Clock::time_point from;
  void begin() { from = Clock::now(); }
  void end() {
    ms.push_back(std::chrono::duration<double, std::milli>(Clock::now() - from).count());
  }
  void report(ge::lab::Lab& lab, const std::string& name) {
    if (ms.empty()) return;
    std::sort(ms.begin(), ms.end());
    double sum = 0;
    for (const double x : ms) sum += x;
    lab.metric(name + ".frame", sum / double(ms.size()), "ms", ge::lab::Det::measured);
    lab.metric(name + ".frame.slow", ms[ms.size() * 9 / 10], "ms", ge::lab::Det::measured);
  }
};

// A monster's middle and how far off it a camera takes its whole body in: by the box it stands in
// (`low`, `high`: its floor and top off its origin).
struct Frame {
  float mid = 14;
  float far = 120;
};
inline Frame frame_of(float low, float high) {
  const float tall = std::max(48.f, high - low);
  return {low + (high - low) * 0.56f, std::max(84.f, tall * 1.55f)};
}

// How far off a wall is along `yaw` (degrees) from `at` (map units), at most `most`.
inline float wall_along(const Clear& clear, sh::Vec3f at, float yaw, float most) {
  const float dx = static_cast<float>(ge::core::libm::cos(yaw * kPi / 180)),
              dy = static_cast<float>(ge::core::libm::sin(yaw * kPi / 180));
  constexpr float kStepU = 16;
  float open = 0;
  for (int i = 1; float(i) * kStepU <= most; i++) {
    const float d = float(i) * kStepU;
    if (!clear({at.x + dx * open, at.y + dy * open, at.z}, {at.x + dx * d, at.y + dy * d, at.z}))
      break;
    open = d;
  }
  return open;
}

// The player's own hurt and pickup tints off the picture: the camera is not his eye.
inline void no_tint(client::FxFrame& frame) {
  frame.screen = {}, frame.screen_dry = {};
  for (double* const tint : {frame.blend, frame.blend_dry, frame.apart, frame.damage})
    std::fill_n(tint, 4, 0.0);
}

inline std::string frame_name(const std::string& kind, int n) {
  std::string digits = std::to_string(n);
  digits.insert(0, size_t(std::max(0, 4 - int(digits.size()))), '0');
  return kind + "-film-" + digits + ".png";
}

}  // namespace shooters_edge::attack_film
