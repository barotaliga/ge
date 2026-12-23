// WHERE THE HELD MODEL IS DRAWN: the first-person weapon's place in the VIEW each display frame,
// from the player's look and stride and what just happened (a shot, a landing, a weapon put away).
// Presentation only: nothing here is fed back to the simulation, and it reads no wall clock.
//
// The held model (viewmodel/held.hpp) has its grip at its origin and its muzzle along +z. The
// placement is an affine from that frame into the view's (+x right, +y up, +z forward, m):
//
//   REST           the grip at `offset_m` from the eye: to the right, down and forward.
//   THE BOB        the eye's own bob (camera/first_person.hpp's, handed in as `bob_m`) moves the
//                  view, and the gun with it; on top of that the gun is pushed forward
//                  `bob_forward` and up `bob_up` of the bob, so it rides into and out of the
//                  picture as the body strides. `bob_side` swings it across, a figure of eight
//                  over two strides, its width that share of the ground speed in metres (m per
//                  m/s), none in the air.
//   THE SWAY       the gun's aim follows the look on a second-order follower (`sway_poles`): a
//                  turn leaves it behind and it catches up with a little overshoot, so it has
//                  weight. Its lag is capped at `sway_max` rad and also slides the grip across by
//                  `sway_shift` m a radian.
//   THE KICK       a shot pushes the grip back (`kick_back` m/s a unit of size) and the muzzle up
//                  (`kick_pitch` rad/s), each on a stiff spring (`kick_poles`) that settles it.
//   THE DIP        a landing pushes the gun down `dip_per_mps` m/s a m/s of fall, on `dip_poles`.
//   PUT AWAY       `lowered` (0 up, 1 away) is chased at 1 / `switch_s` a second; away, the gun
//                  is `lower_m` lower and pitched down by `lower_pitch`.
//   THE BREATH     at rest the gun rises and falls with the holder's breath: `breath_m` deep and
//                  `breath_hz` breaths a second, the muzzle tipping up `breath_pitch` rad at the
//                  top of a breath of that depth. The breath in takes 40% of it, the breath out
//                  the rest. No two breaths are alike: each draws its own depth and length from the
//                  state's stream, and now and then a deeper sigh; the hands also WANDER, a slow
//                  random drift `breath_wander_m` wide. While the body strides, `breath_moving` of
//                  it is kept (the bob covers the rest).
//   EXERTION       how hard the body has just worked, 0..1: it climbs towards the ground speed's
//                  share of `exert_run_mps` over `exert_rise_s` (a landing adds `exert_landing` a
//                  m/s of fall) and falls back over `exert_fall_s`. At 1 the breath is
//                  1 + `exert_rate` times as fast and 1 + `exert_depth` times as deep, and the
//                  wander quicker and wider: a run leaves the gun heaving, settling as the
//                  breath comes back.
//
// `motion` (the player's comfort, 0..1) scales every motion the player did not command, as the
// camera's does. The gun has its own lens, `fov_y` (0: the view's), so a wide view does not
// stretch it; the renderer draws it in its own depth range over the world (it never sinks into
// a wall).
//
// ge:summary The held weapon's place in the view: offset, bob, sway, kick, dip, put-away, breath
// ge:keywords viewmodel view-model first-person weapon gun held place placement offset bob
// ge:keywords gun-bob weapon-bob sway weapon-sway lag inertia kick recoil dip landing switch
// ge:keywords lower raise put-away idle breathing viewmodel-fov frame_viewmodel placement-row
// ge:keywords breath idle-sway weapon-breathing exertion out-of-breath wander
// ge:keywords moved_m anchor arm-reach
// ge:keywords depth-scale stubby-gun viewmodel-size game_turn game_shift_m
// ge:keywords held_to_world held_dir_to_world muzzle-world lens-match muzzle_to_world muzzle-pose
// ge:skill render camera
// ge:test tests/viewmodel_place_test.cpp
#pragma once

#include "camera/follow.hpp"
#include "camera/pose.hpp"
#include "core/prng.hpp"
#include "viewmodel/held.hpp"

namespace ge::viewmodel {

struct PlaceRow {
  double offset_m[3] = {0.13, -0.16, 0.2};  // the grip from the eye: right, up, forward
  double fov_y = 0;                         // the gun's own vertical lens, rad (0: the view's)
  double depth = 1;  // the gun's own forward axis scaled about its origin (a stubbier gun under 1)
  double bob_forward = 0.4;  // share of the eye's bob, forward
  double bob_up = 0.0;       // and up
  double bob_side = 0.0;     // m of swing across a m/s of ground speed
  camera::Poles sway_poles{5.0, 0.6, 0.0};
  double sway_max = 0.12;   // rad
  double sway_shift = 0.0;  // m across a radian of lag
  double kick_back = 1.2;   // m/s a unit of a shot
  double kick_pitch = 2.5;  // rad/s a unit of a shot
  camera::Poles kick_poles{7.0, 0.7, 0.0};
  double dip_per_mps = 0.02;
  camera::Poles dip_poles{3.0, 0.6, 0.0};
  double switch_s = 0.2;
  double lower_m = 0.25;
  double lower_pitch = 0.6;      // rad, muzzle down
  double breath_m = 0.0;         // the rise and fall over a breath at rest, m (0: none)
  double breath_hz = 0.25;       // breaths a second at rest (15 a minute)
  double breath_pitch = 0.0;     // rad the muzzle tips up at the top of a breath `breath_m` deep
  double breath_wander_m = 0.0;  // the hands' slow random drift at rest, m
  double breath_moving = 0.35;   // share of the breath kept while striding
  double exert_run_mps = 8.0;    // ground speed counted as all-out work, m/s
  double exert_rise_s = 4.0;     // s of all-out work to 63% exerted
  double exert_fall_s = 9.0;     // s of rest to fall back 63% of the way
  double exert_landing = 0.02;   // exertion a m/s of a landing's fall
  double exert_rate = 1.4;       // the breath's rate at full exertion: 1 + this times
  double exert_depth = 1.5;      // its depth: 1 + this times
};

// THE TWO ROWS a game starts from: the classic arena feel (the gun rides forward with the bob and
// lags the look a little; nothing swings across; a shallow breath at rest) and a modern one (a
// figure-eight stride sway, more weight on a turn, a deeper breath and wander at rest). A game
// copies one and changes what it likes.
PlaceRow classic_row();
PlaceRow modern_row();

struct PlaceInput {
  double look_yaw = 0, look_pitch = 0;  // rad, the player's look (as the camera takes it)
  double bob_m = 0;                     // the eye's bob this frame
  double stride_s = 0;                  // the bob's clock, s
  double stride_cycle_s = 0.6;          // one stride
  double ground_speed = 0;              // m/s
  bool grounded = true;
  double shot = 0;     // a shot fired this frame: its size (0: none)
  double landing = 0;  // a landing this frame: its fall speed, m/s (0: none)
  double lowered = 0;  // the target: 0 held up, 1 put away
  // A game's own sway and offset on top (a server that sends the gun's angles and place): the
  // turn (yaw right, pitch up, roll right side down, rad) and the shift (right, up, forward, m).
  double game_turn[3] = {0, 0, 0};
  double game_shift_m[3] = {0, 0, 0};
};

struct PlaceState {
  bool fresh = true;
  camera::Follower yaw{}, pitch{};  // the gun's aim chasing the look
  camera::Follower back{}, rise{};  // the kick
  camera::Follower dip{};
  double lowered = 0;
  double clock = 0;  // s since the first frame
  // The breath: how hard the body has just worked (0..1), where in this breath it is (0..1, the
  // breath in ends at 0.4), this breath's depth and length (shares of the row's), and the wander's
  // leg (from, to, s into it, its length).
  double exertion = 0;
  double breath_phase = 0.2;  // a fresh gun starts mid-breath, at its rest place
  double breath_depth = 1, breath_len = 1;
  double breath_amp = -1;  // the depth as it eases to the breath's (-1: fresh, taken at once)
  double wander_from[2] = {0, 0}, wander_to[2] = {0, 0};
  double wander_t = 0, wander_s = 0;
  ge::core::Rng breath_rng = ge::core::make_rng(0xb2ea7);
};

// THE PLACEMENT: the held frame into the view's, three rows of a 3x4 matrix (p' = M (x, y, z, 1)),
// and the lens the gun is drawn with.
struct Placement {
  double m[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
  double fov_y = 0;  // rad; 0: the view's
  // Drawn mirrored across the screen's upright middle (a left-handed player's gun): the whole
  // right-handed picture flipped, the gun's place in the view unchanged (`mirror_lighting`).
  bool mirror = false;
  // How much of the grip's place is a game's own set move of the gun (right, up, forward, m, in the
  // view, before any mirror): already in `m`, so the gun, its muzzle and all that reads them are
  // where `m` says, and a vertex with an anchor (`HeldModel::anchor`) is drawn that share of it
  // back. Zero, or a model with no anchor: `m` alone.
  double moved_m[3] = {0, 0, 0};
  // The pieces it was made of, for a lab's chart: the grip's offset from rest (right, up,
  // forward, m) and the turn (yaw right, pitch up, roll right side down, rad).
  double shift_m[3] = {0, 0, 0};
  double turn[3] = {0, 0, 0};
  double exertion = 0;  // the body's exertion this frame, 0..1
  double breath = 0;    // the breath's own lift this frame, m (its share of shift_m[1])
};

// One display frame of `dt` seconds. `motion` is the comfort scale (0..1).
Placement frame_viewmodel(const PlaceRow& row, const PlaceInput& in, PlaceState& st, double dt,
                          double motion = 1.0);

// A point of the held frame into the view's by a placement.
void place_point(const Placement& p, const float in[3], float out[3]);
// A direction (a normal) into the view's.
void place_vector(const Placement& p, const float in[3], float out[3]);

// A point of the held frame (the muzzle's tip) into the WORLD, where an effect drawn in the
// world's pass (a muzzle flash, its smoke, the shot's light) lines up with the gun drawn through
// its own lens: placed into the view, then moved across at its depth so it lands on the same
// screen ray under the view's lens (x and y times tan(view.fov_y / 2) / tan(gun_fov_y / 2)).
// `gun_fov_y` is the lens the gun is drawn with (the placement's, or 0: the view's, no change).
void held_to_world(const Placement& p, double gun_fov_y, const camera::Pose& view,
                   const float held[3], double out[3]);
// A direction of the held frame (the muzzle's) into the world through the same lens, unit: the
// way from the tip's world point to the world point of the tip moved a step along it.
void held_dir_to_world(const Placement& p, double gun_fov_y, const camera::Pose& view,
                       const float held_at[3], const float held_dir[3], double out[3]);

// THE MUZZLE IN THE WORLD this display frame, for an effect fired from it (render/muzzle.hpp's
// `MuzzlePose`): the barrel's tip on frames `a` and `b` blended by `t` (`muzzle_at`), the way the
// shot leaves (`muzzle_dir`) and the gun's up (held +y, made square to the way), all through
// `held_to_world`'s lens match, so the flame rides the firing animation and the placement's kick.
// `barrel`: which of a gun's `barrels` (-1: the one muzzle).
void muzzle_to_world(const HeldModel& model, int a, int b, double t, const Placement& p,
                     double gun_fov_y, const camera::Pose& view, double at[3], double dir[3],
                     double up[3], int barrel = -1);
// The ends of the model's arc (`arc_at`) in the world, through the same lens; false for a model
// with no arc.
bool arc_to_world(const HeldModel& model, int a, int b, double t, const Placement& p,
                  double gun_fov_y, const camera::Pose& view, double end0[3], double end1[3]);

}  // namespace ge::viewmodel
