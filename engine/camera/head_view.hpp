// THE HEAD'S VIEW: a death camera. When the player dies, the eye moves smoothly from where it was
// to the body's HEAD (a limp body's head bone, a flying head gib, any point the game names) and
// rides it. Two looks:
//
// - UPRIGHT (`kHeadUpright`): the eye rides the head, the view stays level (no roll) and turns
//   steadily toward `look_at` (the body, the scene), by a follower at `turn_rate` a second and
//   never past `pitch_max` above or below the level. A look_at nearer than `near` keeps the look.
// - TUMBLING (`kHeadTurns`): the eye rides the head and the view turns with it: the view held at
//   death, turned by the head's turn since death, so it rolls and tumbles with the body or the gib.
//
// Both ease in over `ease_s` on a smootherstep: the eye from the death eye toward the head as the
// head moves, the turn from none to the head's (a normalised lerp of the quaternion). Coordinate
// free: the game's up, its units, its own forward and up vectors in and out.
//
// ge:summary A death camera: the eye eased onto a head (bone or gib), level or turning with it
// ge:keywords camera death deathcam v_deathcam head gib ragdoll head-view tumble upright ease
// ge:keywords start_head_view step_head_view follow-head
// ge:skill camera
// ge:test tests/camera_head_view_test.cpp
#pragma once

#include <cstdint>

#include "core/quat.hpp"

namespace ge::camera {

using core::Quat;
using core::Vec3;

enum HeadLook : uint8_t {
  kHeadUpright = 1,
  kHeadTurns = 2,
};

struct HeadViewSettings {
  double ease_s = 0.4;     // the move from the death eye onto the head
  double turn_rate = 4;    // the upright look's follower, share of the way a second
  double pitch_max = 1.2;  // rad, the upright look's furthest above or below the level
  double near = 1e-6;      // a look_at nearer than this keeps the look, the game's units
};

// The view a frame: an eye and two unit axes at right angles.
struct HeadAxes {
  Vec3 eye{0, 0, 0};
  Vec3 forward{0, 0, 1};
  Vec3 up{0, 1, 0};
};

struct HeadView {
  HeadAxes start;  // the view at death
  Vec3 forward{0, 0, 1};
  double t_s = 0;
};

// The camera at the moment of death: `eye`, `forward` and `up` as the player saw it.
HeadView start_head_view(const Vec3& eye, const Vec3& forward, const Vec3& up);

// One display frame `dt_s` long: the head's eye and turn since death now, what the upright look
// looks at, the world's up. Allocates nothing.
HeadAxes step_head_view(HeadView& v, double dt_s, HeadLook look, const Vec3& head_eye,
                        const Quat& head_turn, const Vec3& look_at, const Vec3& world_up,
                        const HeadViewSettings& s = {});

// The turn from orientation `from` to orientation `to`, both rotations from one reference
// (`to * from^-1`): a gib's angles at birth and now give its turn since.
Quat turn_between(const Quat& from, const Quat& to);

}  // namespace ge::camera
