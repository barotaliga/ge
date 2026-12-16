// The own body's eye (engine/camera/own_body.hpp) and its cvars: level, the eyes sit ahead only;
// looking down carries them forward and down to the reach (forward levelling off near it), then
// they hold; looking up takes them back; the yaw turns the offset; the eyes never sink under the
// neck's base; the v_body cvars register only for a game that asks, and write the game's build
// over in world units.
//
// ge:summary Tests: the own body's eye on the neck by pitch and yaw, and the v_body cvars
// ge:keywords test camera own-body neck nod eye v_body v_body_ahead v_body_neck v_body_hide
// ge:skill camera testing
#include <cmath>

#include "camera/cvars.hpp"
#include "camera/own_body.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "core/math.hpp"

namespace cam = ge::camera;
namespace con = ge::console;

namespace {

constexpr double kDeg = ge::core::kPi / 180;

bool near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) < tol; }

}  // namespace

TEST(level_the_eyes_sit_ahead_only) {
  const cam::OwnBody b;
  double ahead = 0, up = 0;
  cam::own_body_eye_plane(b, 0, ahead, up);
  CHECK(near(ahead, b.eyes_ahead_m));
  CHECK(near(up, 0));
  const ge::core::Vec3 e = cam::own_body_eye(b, 0, 0);
  CHECK(near(e.x, 0) && near(e.y, 0) && near(e.z, b.eyes_ahead_m));
}

TEST(looking_down_carries_the_eyes_forward_and_down_then_holds) {
  const cam::OwnBody b;
  double last_ahead = b.eyes_ahead_m, last_up = 0;
  for (int deg = 5; deg <= 75; deg += 5) {
    double ahead = 0, up = 0;
    cam::own_body_eye_plane(b, -deg * kDeg, ahead, up);
    // Forward all the way to 60 degrees; past it the nod swings the eyes under the brow and
    // they hold within a few millimetres of the furthest point.
    if (deg <= 60) {
      CHECK_MSG(ahead > last_ahead, "forward at " + std::to_string(deg) + " deg down");
    } else {
      CHECK_MSG(ahead > last_ahead - 0.003, "held at " + std::to_string(deg) + " deg down");
    }
    CHECK_MSG(up < last_up, "down at " + std::to_string(deg) + " deg down");
    last_ahead = ahead;
    last_up = up;
  }
  // About 6 cm further forward and 14 cm lower at the reach.
  CHECK_MSG(last_ahead - b.eyes_ahead_m > 0.05 && last_ahead - b.eyes_ahead_m < 0.08,
            "forward at the reach: " + std::to_string(last_ahead - b.eyes_ahead_m));
  CHECK_MSG(last_up < -0.12 && last_up > -0.17, "down at the reach: " + std::to_string(last_up));
  // Past the reach the eyes turn alone.
  double ahead = 0, up = 0;
  cam::own_body_eye_plane(b, -89 * kDeg, ahead, up);
  CHECK(near(ahead, last_ahead) && near(up, last_up));
  // The eyes never sink under the neck's base, the top of the body below them.
  CHECK(up > -b.neck_below_m);
}

TEST(looking_up_takes_the_eyes_back) {
  const cam::OwnBody b;
  double ahead = 0, up = 0;
  cam::own_body_eye_plane(b, 45 * kDeg, ahead, up);
  CHECK(ahead < b.eyes_ahead_m);
  double held_a = 0, held_u = 0;
  cam::own_body_eye_plane(b, 80 * kDeg, held_a, held_u);
  double reach_a = 0, reach_u = 0;
  cam::own_body_eye_plane(b, 60 * kDeg, reach_a, reach_u);
  CHECK(near(held_a, reach_a) && near(held_u, reach_u));
}

TEST(the_yaw_turns_the_offset) {
  const cam::OwnBody b;
  const double pitch = -50 * kDeg;
  double ahead = 0, up = 0;
  cam::own_body_eye_plane(b, pitch, ahead, up);
  // Yaw 90 deg: forward is +x.
  const ge::core::Vec3 e = cam::own_body_eye(b, ge::core::kPi / 2, pitch);
  CHECK(near(e.x, ahead) && near(e.y, up) && near(e.z, 0, 1e-12));
  cam::Pose p;
  p.eye = {1, 2, 3};
  p.yaw = ge::core::kPi / 2;
  p.pitch = pitch;
  cam::place_own_body_eye(b, p);
  CHECK(near(p.eye.x, 1 + ahead) && near(p.eye.y, 2 + up) && near(p.eye.z, 3, 1e-12));
}

TEST(the_body_cvars_register_only_when_asked_and_write_the_build) {
  con::Console none;
  cam::CameraCvars w;
  cam::add_camera_cvars(none.cvars(), w, {});
  CHECK(none.cvars().find("v_body") == nullptr);

  con::Console console;
  cam::CameraCvars v;
  cam::CameraDefaults d;
  d.unit_m = 0.025;  // a world unit of 2.5 cm
  d.body_rows = true;
  d.body.eyes_ahead_m = 0.12;
  cam::add_camera_cvars(console.cvars(), v, d);
  CHECK(console.cvars().find("v_body") != nullptr);
  CHECK(!v.body);
  // The defaults leave the game's build.
  cam::OwnBody b = cam::own_body_of(v);
  CHECK(near(b.eyes_ahead_m, 0.12) && near(b.neck_below_m, d.body.neck_below_m));
  console.execute("v_body 1; v_body_ahead 6; v_body_neck 10; v_body_hide 4");
  CHECK(v.body);
  b = cam::own_body_of(v);
  CHECK(near(b.eyes_ahead_m, 0.15));
  CHECK(near(b.neck_below_m, 0.25));
  CHECK(near(b.neck_behind_m, d.body.neck_behind_m * 0.25 / d.body.neck_below_m));
  CHECK(near(b.hide_below_m, 0.10));
}

TEST(a_build_handed_in_takes_the_players_lengths_over_it) {
  con::Console console;
  cam::CameraCvars v;
  cam::CameraDefaults d;
  d.body_rows = true;
  cam::add_camera_cvars(console.cvars(), v, d);
  cam::OwnBody big;
  big.eyes_ahead_m = 0.2;
  big.hide_below_m = 0.3;
  CHECK(near(cam::own_body_of(v, big).eyes_ahead_m, 0.2));
  console.execute("v_body_hide 0.15");
  const cam::OwnBody b = cam::own_body_of(v, big);
  CHECK(near(b.eyes_ahead_m, 0.2) && near(b.hide_below_m, 0.15));
}
