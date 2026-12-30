// A BODY'S MOVE, the arithmetic every game on this technology moves its players with: the view a
// command turns to and its three axes, the depth of the water the body stands in, friction, the
// wish (flat, on the ground plane, in three dimensions) and its worth by the command, the pull
// toward it (on the ground, in the air, held to a cap), the run along a slope, the way the legs
// face, the bank a swimmer climbs onto, the corpse slowing and the snap to whole units. The game
// keeps its step's order, its records and its numbers (a game's rates, caps and boxes), and calls
// these in the order it moves; its collision half (shooter/collision.hpp) carries the box.
//
// Precision: every operation is a 32-bit float one in the order written, an integer in a float
// expression first made a float. A double enters only for a square root of a float and the
// view's sines and cosines (of a float angle in radians), each rounded to float at once, so a
// game's move built on these agrees with its predicting client to the bit.
//
// ge:summary A body's move: view turns and axes, water depth, friction, the wish and the pull
// ge:keywords gen3 body-move player-move friction accelerate air-accelerate strafe-jump wish
// ge:keywords command-scale view-angles view-axes delta-angles water-level water-jump wade
// ge:keywords slope along-plane movement-dir snap corpse noclip step-size step-event
// ge:keywords grip grip-pull slope-keep
// ge:keywords legs-turn wide-precision
// ge:skill gen3 move
// ge:test tests/gen3_body_move_test.cpp
#pragma once

#include <cstdint>

#include "shooter/vec.hpp"

namespace ge::gen3 {

using ge::shooter::Vec3f;

// THE VIEW.

// How far up or down the move lets a view look, 65536ths of a turn (87.9 degrees).
inline constexpr int32_t kSteepest = 16000;

// The view a command turns to: each angle the command's 16-bit turn plus the state's `delta` as
// a wrapping 16-bit sum, the pitch held within `steepest` turns by moving the delta (so the view
// stays there while the mouse goes on), in degrees.
struct ViewTurn {
  float angles[3] = {};
};
ViewTurn view_turn(const int32_t cmd_angles[3], int32_t delta[3], int32_t steepest = kSteepest);

// The view's three axes from its angles (pitch, yaw, roll in degrees): forward by the pitch and
// the yaw, then right and up rolled about it.
ge::shooter::ViewAxes view_axes(const float angles[3]);

// THE WATER.

// How deep the body stands: 0 dry, 1 at the feet, 2 at the waist, 3 over the eyes, sampled one
// unit above the box's bottom, then halfway and all the way up to the view; `type` the contents
// at the feet. `contents` answers the contents at a point.
struct WaterDepth {
  int32_t level = 0;
  int32_t type = 0;
};
template <class Contents>
WaterDepth water_depth(Vec3f origin, float box_bottom, int32_t view_height, int32_t water_mask,
                       Contents&& contents) {
  WaterDepth d;
  Vec3f point{origin.x, origin.y, origin.z + box_bottom + 1.0f};
  int32_t cont = contents(point);
  if (!(cont & water_mask)) return d;
  const int32_t eyes = view_height - static_cast<int32_t>(box_bottom);
  const int32_t waist = eyes / 2;
  d.type = cont;
  d.level = 1;
  point.z = origin.z + box_bottom + static_cast<float>(waist);
  if (!(contents(point) & water_mask)) return d;
  d.level = 2;
  point.z = origin.z + box_bottom + static_cast<float>(eyes);
  if (contents(point) & water_mask) d.level = 3;
  return d;
}

// Whether a swimmer at waist depth can climb out onto a bank ahead: solid 30 units along the
// level `forward` at 4 up, and nothing 16 above that.
template <class Contents>
bool bank_ahead(Vec3f origin, Vec3f forward, int32_t solid, Contents&& contents) {
  Vec3f flat{forward.x, forward.y, 0};
  ge::shooter::normalize(flat);
  Vec3f spot = ge::shooter::mad(origin, 30, flat);
  spot.z += 4;
  if (!(contents(spot) & solid)) return false;
  spot.z += 16;
  return contents(spot) == 0;
}

// FRICTION.

// What slows a body this step. On ground that brakes (`ground`: the game's rule, standing on it
// and not slick or knocked loose), a speed under `stop_speed` slows as if it were that fast, so
// a body stops; water slows by `water_friction` a level of depth; each `extra` rate (a power's
// flight, a spectator's drift) slows by its own, in the order given. `walking`: the rise along a
// slope is no speed. Below one unit a second the body stops: across the level only
// (`stop_all` false, so a still swimmer sinks) or wholly.
struct Friction {
  bool walking = false;
  bool ground = false;
  float friction = 6, stop_speed = 100;
  int32_t water_level = 0;
  float water_friction = 1;
  float extra[2] = {};
  int extra_count = 0;
  bool stop_all = false;
  float seconds = 0;
};
Vec3f apply_friction(Vec3f velocity, const Friction& f);

// THE WISH.

// The way the body wants to go, and how fast.
struct MoveWish {
  Vec3f dir;
  float speed = 0;
};
// A wish from a wished velocity: its direction and its length.
MoveWish move_wish(Vec3f velocity);

// What a command's three wishes are worth: `speed` at full deflection (127) of the largest,
// whatever the others are, so a diagonal runs no faster; 0 with no wish.
float command_scale(int32_t speed, int32_t forward, int32_t right, int32_t up);
// The same worth in double where a game works it so: the length rounded to float, the speed times
// the largest in float, then divided by 127 x the length in double and rounded once.
float command_scale_wide(int32_t speed, int32_t forward, int32_t right, int32_t up);

// The wished velocity from the view's axes and the command's forward and side wishes:
// - flat: the axes laid level (each made level and unit in place), the wish on them;
// - on the ground: the axes laid level, turned onto the ground plane (`overclip` as the
//   collision's), made unit in place, the wish on them, rising with the slope;
// - in three dimensions (swimming, flying): the axes as they are, each wish times `scale`, the
//   up wish straight up.
Vec3f flat_wish(Vec3f& forward, Vec3f& right, float fmove, float smove);
Vec3f ground_wish(Vec3f& forward, Vec3f& right, Vec3f normal, float overclip, float fmove,
                  float smove);
Vec3f wish_3d(Vec3f forward, Vec3f right, float scale, float fmove, float smove, float umove);

// A wish's speed held to `cap`.
inline void cap_wish(MoveWish& w, float cap) {
  if (w.speed > cap) w.speed = cap;
}
// The share of the run left wading at `water_level` (0..3) down to `swim_scale` over the eyes.
float wade_scale(int32_t water_level, float swim_scale);
// The same share in double where a game works it so: the depth (level / 3) rounded to float, the
// share worked in double and rounded once.
float wade_scale_wide(int32_t water_level, float swim_scale);

// THE PULL.

// Speed added along the wish until the velocity's part along it reaches the wish's speed, at most
// `accel` x seconds x the wish's speed. Only that part is measured, so a wish held to the side of
// a fast velocity keeps adding: the strafe jump.
Vec3f pull(Vec3f velocity, const MoveWish& wish, float accel, float seconds);
// The air's pull with the gain measured against a wish held to `cap` (above 0) while the rate
// still takes the whole wish, so a wish to the side keeps adding however fast the body goes.
// `cap` 0, or a wish within it: `pull`.
Vec3f air_pull(Vec3f velocity, const MoveWish& wish, float accel, float cap, float seconds);

// The ground's pull for a body with a grip of its own (`grip`, 1 for a plain body): `pull`'s gain,
// capped to the room, then on the ground (`grounded`) divided by the grip (worked in double and
// rounded to float) and capped to the room again. Off the ground it is `pull`.
Vec3f grip_pull(Vec3f velocity, const MoveWish& wish, float accel, float seconds, bool grounded,
                float grip);

// The velocity turned onto a plane at the speed it had, so a slope neither slows nor speeds it.
Vec3f along_plane(Vec3f velocity, Vec3f normal, float overclip);

// How a walk keeps its speed on a slope. `always`: `along_plane`. `ahead`: only when the turned
// velocity still points the way the body went (a float dot above zero); otherwise the turned
// velocity is kept as it is; either way a velocity with nothing across the ground stops the walk.
// `across`: when nothing is left across the ground (the turned
// velocity's x and y both exactly zero) the turned velocity is kept as it is and the walk stops;
// otherwise the speed is kept.
enum class SlopeKeep : uint8_t { always, ahead, across };
struct SlopeTurn {
  Vec3f velocity;
  bool stopped = false;  // nothing across the ground: the walk ends here, no slide
};
SlopeTurn slope_keep(Vec3f velocity, Vec3f normal, float overclip, SlopeKeep keep);

// THE REST.

// Which of eight ways the wish runs against the view, for the legs' turn: counted from straight
// ahead round by the left; with no wish, `was`, a sidestep's turned to the nearest way ahead.
int32_t move_way(int32_t was, int32_t right, int32_t forward);

// How big a step up the view smooths: 0 for a rise of 2 units or less, then 1 under 7, 2 under
// 11, 3 under 15 and 4 above; the game sends its own event for each size.
inline int32_t step_size_class(float rise) {
  if (!(rise > 2)) return 0;
  if (rise < 7) return 1;
  if (rise < 11) return 2;
  return rise < 15 ? 3 : 4;
}

// A corpse on the ground slows by `slow` units a second each step.
Vec3f corpse_slow(Vec3f velocity, float slow = 20);

// A float rounded to a whole number, halves to even, a zero result +0: the move's last act on
// each part of the velocity, so a velocity sent whole predicts the same.
float snap_whole(float v);

// How far the legs turn from the view toward where the body really went this step, in whole
// degrees within +-`limit`: the yaw of the origin's change `moved` against `view_yaw`, wrapped to
// +-180 on the 16-bit circle and cut toward zero; walking backwards (`forward` below zero) it is
// measured from behind. 0 off the ground, with no forward or side wish, or when the body moved no
// more than 5 units a second.
int32_t legs_turn(Vec3f moved, float seconds, float view_yaw, int32_t forward, int32_t right,
                  bool grounded, int32_t limit = 75);

}  // namespace ge::gen3
