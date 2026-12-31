// THE PLAYER'S VIEW, FRAME BY FRAME: what the window (and the `se-client` lab, which draws the
// window's frame without a window) keeps between frames to show the listen server. No GPU.
//
// - THE EYES (`frame_view`): engine/camera's classic first-person rig (`classic_first_person`) on
//   the player (view.hpp's subject), its numbers the player's camera cvars (`v_bob`,
//   `v_rollangle`, `v_kickpitch`... at the classic defaults, camera/cvars.hpp, `add_view_cvars`
//   below): the view height from the mod's view offset (16 units under the origin dead, the
//   view rolled 80 degrees), a step up the stairs smoothed, the stride's bob, the strafe's roll, a
//   forced view (a spawn, a teleport) cut to at once; a blow the player took (Listen::blows)
//   tips the view toward where it came from by its count (half the armour and blood it took, at
//   least `kKickCountMin`) times `v_kickroll` and `v_kickpitch`, fading over `v_kicktime`; the
//   program's punch (its recoil kick, decaying on the server) is added to the view's angles,
//   never the aim. `docs/camera.md` § Shooter's Edge's view. When the rules work the view out
//   themselves (Quake II's, `PlayerState::rules_view`), their eye offset and kick angles are
//   drawn between their last two frames and the rig adds no bob, roll or kick of its own; a step
//   up is eased at `kRulesStepRate` within `kRulesStepMost`; dead, the view is the rules'.
//   With `ViewState::lerp` (`r_lerpmove`) the eye's place is drawn one server frame behind,
//   between the last two states (as the models are, model_lerp.hpp), so moving never shudders
//   when the server's 72 or 77 frames a second fall unevenly on the display's; the look is the
//   mouse's every frame, never behind. A forced view or a move over `kEyeSnapUnits` cuts.
// - THE MISSILES in flight and the BLASTS (where the mod's explosions went off,
//   Listen::explosions, kept for `kBlastS`): what the effects (world_fx.hpp) are thrown from.
//
// ge:summary The player's view frame by frame: the first-person eyes, the missiles and blasts
// ge:keywords present view-state frame_view first-person eyes landing-dip teleport missiles
// ge:keywords rockets blasts damage-kick hit-kick punchangle punch blows eye-lerp smooth-eye
// ge:keywords add_view_camera_cvars classic-view view-bob strafe-roll dead-roll v_kickpitch
// ge:keywords v_viewheight eye-lift
// ge:skill camera ui shooter
// ge:test tests/shooters_edge_listen_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <vector>

#include "bsp/map.hpp"
#include "camera/cvars.hpp"
#include "camera/first_person.hpp"
#include "render/view.hpp"
#include "shooters_edge/classic/stride_view.hpp"
#include "shooters_edge/client/figures/own_body.hpp"
#include "shooters_edge/client/held/arms_kick.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/view/rules_view.hpp"
#include "shooters_edge/client/view/view_jolt.hpp"

namespace shooters_edge::client {

inline constexpr double kBlastS = 0.5;         // a blast is kept, s
inline constexpr double kRulesFrameS = 0.1;    // s: Quake II's rules run a frame every tenth
inline constexpr double kRulesStepRate = 180;  // units/s: a step's 18 units over a tenth (Quake II)
inline constexpr double kRulesStepMost = 20;   // the most it lags, units (Quake II)
inline constexpr double kKickCountMin = 10;    // the least count a blow kicks the view by
inline constexpr double kDeadRollDeg = 80;     // the view's roll dead
inline constexpr float kEyeSnapUnits = 64;     // the eye moving farther in one state: not between

struct Blast {
  ge::camera::Vec3 at;     // engine metres
  double t = 0;            // when it went off, s
  sh::Vec3f map_at;        // map units (the effects' sprite stands there)
  bool no_sprite = false;  // its light alone (Quake II's cl_disable_explosions)
};

// Quake III Arena's walking view on any game (classic/stride_view.hpp), as the player turns it:
// `v_stride` and `v_stride_gun` (off by default: each game keeps its own feel) and the feel.
struct StrideSettings {
  bool view = false;  // v_stride: the stride's bob and the run's tilt in place of the game's own
  bool gun = false;   // v_stride_gun: the held weapon swayed by the stride
  double up = 0.005, pitch = 0.002, roll = 0.002, run_pitch = 0.002, run_roll = 0.005;
};

struct ViewState {
  // The rig's row: the classic one with the player's cvars over it (`apply_view_cvars`).
  ge::camera::FirstPersonRow row = ge::camera::classic_first_person(ge::bsp::kUnitM);
  double viewheight_m = 0;  // v_eyeheight over the origin; 0: the mod's view offset
  ge::camera::FirstPersonState eyes;
  ge::camera::Pose pose;  // the last frame's eye
  std::vector<Missile> missiles;
  std::vector<Blast> blasts;
  std::size_t explosions_seen = 0;  // of Listen::explosions
  std::size_t blows_seen = 0;       // of Listen::blows
  bool was_grounded = true;
  bool gun_kick = false;  // v_gunkick: the program's punch on the view (apply_view_cvars)
  double motion = 1;      // v_motion: the share of the uncommanded motion kept (apply_view_cvars)
  float fall_speed = 0;   // the last frame's vertical speed, units/s
  // The eye drawn between the server's states (r_lerpmove; off: each state as run): the last two
  // states' places of the player and their server times.
  bool lerp = false;
  sh::Vec3f eye_prev, eye_now;
  double eye_prev_s = -1, eye_now_s = -1;
  // The rules' own view (PlayerState::rules_view) at their last two frames and as drawn between.
  sh::Vec3f offset_prev, offset_now, kick_prev, kick_now, offset, kick;
  // Quake II's weapons on other rules: their kick read off the hand's frames (arms_kick.hpp).
  ArmsKick arms_kick{};
  float fov_prev = 0, fov_now = 0;  // the rules' field of view (Quake II's) at those frames
  // The rules' view as the player turns it (rules_view.hpp; null its defaults) and the window's
  // width over its height, which the field of view across is kept on with `adjust_fov` off.
  const RulesView* rules_settings = nullptr;
  double aspect = 4.0 / 3.0;
  // The idle sway's shape (v_ipitch_*, v_iyaw_*, v_iroll_*): pitch, yaw, roll; rad/s, degrees.
  double idle_cycle[3] = {1, 2, 0.5}, idle_level[3] = {0.3, 0.3, 0.1};
  // The stride view (bound by add_stride_cvars) and its clock, run by the player's speed.
  StrideSettings stride;
  ge::classic::StrideClock stride_clock;
  int64_t rules_frame = -1;   // Quake II's rules frame the kick and offset were last taken at
  double rules_frame_s = -1;  // the server's time it was taken at
  // YOUR OWN BODY IN YOUR EYES (v_body, own_body.hpp): `body` the switch and `body_build` the
  // build the eye rides on (the game's figure's, the player's v_body_* over it). Each frame
  // `frame_view` puts the eye on its neck when the body is seen (alive, no intermission, a server)
  // and leaves where the drawn figure is cut in `body_cut` (off: not seen).
  bool body = false;
  ge::camera::OwnBody body_build;
  OwnBodyCut body_cut{};
  double breath = 0;  // v_breath: the breathing head's scale (apply_view_cvars), 0 off
  OwnBreath breathing;
  ViewJolt jolt;  // v_jolt: what blasts, blows and hard landings do to the eye (view_jolt.hpp)
};

// The camera's cvars a player turns (v_bob, v_bob_cycle, v_bob_up, v_rollangle, v_rollspeed,
// v_kicktime, v_kickpitch, v_kickroll, v_idlescale, fov, v_eyeheight...) at the classic
// look's defaults in map units, bound to `out`.
void add_view_camera_cvars(ge::console::Cvars& c, ge::camera::CameraCvars& out);
// The cvars written over the classic row into `v` (once a frame, before `frame_view`).
void apply_view_cvars(const ge::camera::CameraCvars& c, ViewState& v);
// The stride view's cvars (v_stride, v_stride_gun, v_stride_up, v_stride_pitch, v_stride_roll,
// v_stride_runpitch, v_stride_runroll) bound to `out`.
void add_stride_cvars(ge::console::Cvars& c, StrideSettings& out);
// `add_view_camera_cvars` and `add_stride_cvars` at once.
inline void add_view_camera_cvars(ge::console::Cvars& c, ge::camera::CameraCvars& out,
                                  StrideSettings& stride) {
  add_view_camera_cvars(c, out);
  add_stride_cvars(c, stride);
}
// `apply_view_cvars` with the stride view's settings copied into `v` beside them.
inline void apply_view_cvars(const ge::camera::CameraCvars& c, const StrideSettings& stride,
                             ViewState& v) {
  apply_view_cvars(c, v);
  v.stride = stride;
}
// The stride view on `pose`: `clock` run `dt` s at `velocity` (map units a second) when either
// setting is on, then with v_stride on and `walk` (no game's own view motion, alive) the stride
// and the run's tilt for `view_angles` (map degrees) laid on, scaled by `motion`.
void stride_pose(const StrideSettings& st, ge::classic::StrideClock& clock, sh::Vec3f velocity,
                 sh::Vec3f view_angles, bool on_ground, bool walk, double dt, double motion,
                 ge::camera::Pose& pose);
// What the stride turns the held weapon by (map pitch, yaw, roll, degrees) at `velocity` (map
// units a second) on `clock`, scaled by `motion`; zero with v_stride_gun off or dead. `t` is the
// client's clock, s.
std::array<float, 3> stride_gun_angles(const StrideSettings& st,
                                       const ge::classic::StrideClock& clock, sh::Vec3f velocity,
                                       bool dead, double t, double motion);
// The intermission's idle sway at `clock` s (v_ipitch_*, v_iyaw_*, v_iroll_*) on a view's angles,
// rad: a map played here and a recording's intermission alike.
void intermission_sway(const ViewState& v, double clock, double& pitch, double& yaw, double& roll);

// The eye after `frames` server frames this wall frame of `dt` s at time `t` s (the missiles and
// blasts brought up to date too). The view's eye, look, fov and near are set; nothing else.
ge::render::FrameView frame_view(const Listen& l, ViewState& v, int frames, double t, double dt);

}  // namespace shooters_edge::client
