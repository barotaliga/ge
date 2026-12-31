// THE HAND: what Shooter's Edge's first-person weapon does from display frame to display frame,
// given what the game says happened (the weapon the player holds, a shot fired), on top of the
// engine's placement (viewmodel/place.hpp). Presentation only: it reads the simulation's word and
// feeds nothing back.
//
// - THE SWITCH: when the game's weapon changes, the weapon in the hand is put away, swapped for
//   the new one at the bottom, and raised again, the whole in `r_viewmodel_switch` s (a fifth of a
//   second: `kSwitchDownShare` of it down, the rest up); asked for another on the way, it goes on
//   down and raises the last one asked for. A shot of the new weapon during the switch (the
//   simulation changed it at once) takes the old weapon out of the picture and RUSHES the new one
//   up from low in the picture (`kRushFrom`, or from where it is, already rising),
//   `r_viewmodel_switch_fire` times faster, firing as it comes: the shot is never held back by the
//   picture. 0 switches at once.
// - THE SHOT: the weapon's kick (weapons.hpp) handed to the placement, and its FLASH: a point
//   light at the muzzle (held_to_world: where the gun's own lens puts it in the world), fading over
//   the weapon's `flash_s`, for the world's lamps and the gun's own light (`light_held`).
// - THE ANIMATION: a shot plays the model's `fire` clip from its start (the pump racked, the
//   barrels turned, the axe's swing: viewmodel::held_clip_frames), handed out as the frames to
//   draw; a model without one draws its rest frame. A model with several `fire` clips (its TAKES:
//   a classic axe's two swings) plays one a shot: the take whose frames hold the frame the game
//   says the shot starts on (`HandInput::fire_frame`, a classic mod's weapon frame), or, when the
//   game does not say, one picked at random with even odds, as Quake picks a swing. A
//   clip stepped a frame a shot (`HeldClip::frame_a_shot`, a nailgun held firing) goes one frame
//   round on each shot and holds it, and the shot's muzzle, flash and fire are on the barrel that
//   frame fires from: the nailgun's two in turn, the super nailgun's cluster one barrel at a time.
//   With `ViewSettings::lerp` each shot's frame is drawn FROM THE LAST SHOT'S (or from rest on the
//   first) over the clip's frame time, so the barrels turn and the slide runs every display frame
//   instead of jumping ten times a second, then held there until the next shot; the model's own
//   flash is drawn at the shot's frame, never stretched between two frames (render/viewmodel.hpp).
//   Without it each shot's frame is shown at once and held. A clip played or held ends by flowing
//   back to the rest frame over a frame's time, never a jump.
// - DEATH (`HandInput::dead`): the weapon sinks out of view (`kDeathLowerS`), up with a new life.
// - A CLASSIC GAME'S OWN WEAPONS (`Hand::at_eye`): models authored at the eye, placed by the
//   classic row (`eye_row`) with no offset of their own; the kick, the flash and the fire are
//   still each weapon's look.
// - THE PLAYER'S CVARS (`ViewSettings`, `add_view_cvars`; each one's unit and range in its help),
//   all archived: r_viewmodel (0: still switches and flashes, unseen), r_viewmodel_fov
//   (across at 4:3, as fov), r_viewmodel_x/y/z (game units), r_viewmodel_sway (sway, stride and
//   breath), r_viewmodel_idle, r_viewmodel_idle_rate, r_viewmodel_idle_exertion (place.hpp's THE
//   BREATH), r_viewmodel_center (1, the default: centred under the crosshair, nearer and higher by
//   kCentreNearM, kCentreRiseM; 0 to the right), r_viewmodel_hands (0: the weapon alone),
//   r_viewmodel_switch and r_viewmodel_switch_fire (THE SWITCH).
// - THE MUZZLE each frame: where the barrel's tip is in the world (the firing animation's frame,
//   the kick, the lens match), the way it points and the gun's up, for the engine's muzzle fire
//   (render/muzzle.hpp) the window stages from it; `fired` says a shot left it this frame.
//
// ge:summary Shooter's Edge's first-person hand: the switch, the shot's kick and flash, the cvars
// ge:keywords shooters-edge viewmodel hand weapon-switch put-away raise shot kick flash-light
// ge:keywords muzzle-light r_viewmodel r_viewmodel_fov r_viewmodel_x r_viewmodel_y r_viewmodel_z
// ge:keywords r_viewmodel_sway gun_shift_units gun_lens_k hold_idle idle-frames q2-idle-run
// ge:keywords step_hand held_row add_view_cvars view-settings fire-clip animation frames death
// ge:keywords r_viewmodel_center centred-weapon centered r_viewmodel_hands hide-hands muzzle-pose
// ge:keywords at_eye eye_row classic-weapons axe-swing two-swings takes fire_frame weaponframe
// ge:keywords r_viewmodel_idle r_viewmodel_idle_rate r_viewmodel_idle_exertion idle-sway breathing
// ge:keywords breath r_viewmodel_switch r_viewmodel_switch_fire switch-speed rushed-raise
// ge:keywords fire-during-switch gun_offset_m eye_drop switch-lowers-out-of-view
// ge:keywords r_viewmodel_size r_viewmodel_offset cl_gun_x cl_gun_y cl_gun_z cl_gunfov
// ge:keywords gun_moved_m shoulder-anchor sleeve
// ge:keywords gun_next gun_prev gun_model add_gun_commands gun-frame-override
// ge:skill render shooter
// ge:test tests/shooters_edge_view_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>

#include "camera/pose.hpp"
#include "console/console.hpp"
#include "console/cvar.hpp"
#include "core/prng.hpp"
#include "shooters_edge/view/weapons.hpp"
#include "viewmodel/light.hpp"

namespace shooters_edge::view {

struct ViewSettings {
  bool draw = true;                 // r_viewmodel
  double fov_deg = 0;               // r_viewmodel_fov, across at 4:3 (0: the view's)
  double gun_units[3] = {0, 0, 0};  // r_viewmodel_x, _y, _z: right, up, forward, game units
  double sway = 1;                  // r_viewmodel_sway
  double idle = 1;                  // r_viewmodel_idle
  double idle_rate = 15;            // r_viewmodel_idle_rate, breaths a minute at rest
  double idle_exertion = 1;         // r_viewmodel_idle_exertion
  int centre = 1;                   // r_viewmodel_center: 1 middle, 0 right, -1 left
  bool hands = true;                // r_viewmodel_hands
  bool shots = true;                // r_viewmodel_shots: his own shots drawn from its muzzle
  int hand = 0;      // Quake II's `hand` (user info): 1 left, 2 in the middle (no weapon drawn)
  int gun = 1;       // Quake II's `cl_gun`: 0 or -1 none, 1 by `hand`, 2 always right, 3 left
  double alpha = 1;  // Quake II's `r_viewmodel_alpha`: how solid the weapon is drawn, 0..1
  bool cloak =
      true;  // r_viewmodel_cloak: clear glass while he is unseen (client/held/held_cloak.hpp)
  bool last_fired =
      false;         // r_viewmodel_lastfired (every game's): a recording shows the last fired
  bool lerp = true;  // r_lerpmodels (bound with the picture's): a clip's end flows back to rest
  double switch_s = 0.2;   // r_viewmodel_switch, s a whole switch takes (0: at once)
  double switch_fire = 4;  // r_viewmodel_switch_fire, a shot's speed-up of the raise
  bool reload = true;      // r_viewmodel_reload: a weapon with a `reload` clip is loaded again
  double size = 1;         // r_viewmodel_size (Quake's): depth 0.5 + size / 2
  double unit_m = 0.025;   // a game unit, m (the brush maps')
  // THE CLASSIC LOOK'S MOTION (vid_classic 1: r_quality 0): a weapon at the eye turns with the
  // look at once, never breathes, kicks or dips, and rides the bob alone (r_viewmodel_sway still
  // scales that bob and a game's own sway; r_viewmodel_idle 0 holds a game's idle run, hold_idle).
  // Quake's own also sits `classic_lift` game units up
  // the WORLD's axis (`classic_gun_lift`), so it slides back looking down, and ignores the roll.
  bool classic = false;
  double classic_lift = 2;
  // The developer's look at a weapon (`gun_next`, `gun_prev`, `gun_model`): a frame shown in place
  // of the one the game asks (0: the game's) and a weapon of the game's set shown in place of the
  // one held (-1: the game's). Neither is a setting: nothing saves them.
  int gun_frame = 0;
  int gun_model = -1;
};

// Quake's lift of its weapon over the eye, game units along the world's up, by how much of the
// status bars `viewsize` draws: 2 at 100, 1 at 110 and 90, 0.5 at 80, none at any other.
double classic_gun_lift(int viewsize);

// The side the weapon is drawn on: 0 not drawn, 1 right, -1 mirrored to the left. `cl_gun` 1
// follows `hand` (0 right, 1 left, 2 none); 2 and 3 force right and left whatever the hand.
// `r_viewmodel_center` -1 is the left wherever nothing above asks a side of its own.
int gun_side(const ViewSettings& s);

// The player's move of the gun, m, right, up and forward: `r_viewmodel_x/y/z` in game units.
void gun_offset_m(const ViewSettings& s, double out[3]);

// THE GUN'S SHIFT AS THE WORLD SEES IT: where the muzzle the player sees has gone from where the
// game holds the gun, game units along the view's right, up and forward: `r_viewmodel_x/y/z`,
// mirrored with a gun drawn on the left, and widened by the gun's own lens (`lens_k`: the view's
// lens over the gun's, 1 when they are one). Zero when no gun is drawn (r_viewmodel 0, `hand`
// 2). What the player sees of his own shots starts there (client/held/own_shots.hpp).
void gun_shift_units(const ViewSettings& s, double lens_k, double out[3]);
// The lens share above for a view of `view_fov_y` rad up and down.
double gun_lens_k(const ViewSettings& s, double view_fov_y);

// How far a model authored at the eye (`eye_row`) drops and tips when put away, m and rad, at the
// least: a gun held low is just out of the picture's bottom edge at the bottom of a switch, so
// every frame of a fast switch shows the weapon moving instead of most of it spent out of view; a
// taller one drops as far as `eye_drop` says.
inline constexpr double kEyeLowerM = 0.07;
inline constexpr double kEyeLowerPitch = 0.3;

// How far a model authored at the eye drops when put away, m: enough that, tipped by the row's
// `lower_pitch`, every vertex of its rest frame is `kEyeDropMarginM` under the picture's bottom
// edge (`fov_y` rad up and down, the gun's own lens when it has one), never less than the row's
// `lower_m`. A tall weapon (the axe, held upright) drops farther than a gun held low.
inline constexpr double kEyeDropMarginM = 0.004;
double eye_drop(const vm::HeldModel& model, const vm::PlaceRow& row, double fov_y);

// The share of a switch spent putting the old weapon away; the rest raises the new one.
inline constexpr double kSwitchDownShare = 0.4;

// How far put away a weapon rushed up by a shot during a switch starts (0 up, 1 out of view):
// low in the picture, but in it, so the frame the shot leaves shows the weapon it left from.
inline constexpr double kRushFrom = 0.7;

// How long the weapon takes to sink out of view when the player dies, s: slower than a switch's
// put-away, so the death reads as the hand letting go. It comes back up at the switch's pace.
inline constexpr double kDeathLowerS = 0.6;

// THE RELOAD (r_viewmodel_reload): a weapon whose model has a `reload` clip is loaded again once it
// has been still this long after its last shot, s. It is a thing to see and nothing else: a shot, a
// weapon change or a death ends it on that frame, so it never keeps a player from firing. A model
// without the clip (every classic game's own) does nothing.
inline constexpr double kReloadAfterS = 0.8;

// How much nearer and higher a centred weapon is held than the place to the right, m
// (r_viewmodel_center): seen down its length it would read as a thin stub, so it is brought in
// and lifted until its body shows; its muzzle still sits under the crosshair, not on it.
inline constexpr double kCentreRiseM = 0.01;
inline constexpr double kCentreNearM = 0.01;
// The most a centred weapon rises however high the player asks (r_viewmodel_y), m, neared
// smoothly: it sits right under the eye, and any higher the view would be from inside it.
inline constexpr double kCentreMostRaiseM = 0.014;

// How far the player's own r_viewmodel_x, _y and _z move a weapon of the built set from its look's
// place (right, up, forward, m; a centred one's raise under its cap). The arms' anchors stay out
// of it (`Placement::moved_m`), so the sleeve's end never rises into the picture with the gun.
void gun_moved_m(const WeaponLook& look, const ViewSettings& s, double out[3]);

// `gun_next` and `gun_prev` (the frame shown, one on or back, held at 0; each says "frame <n>") and
// `gun_model <name>` (the weapon of `held` named `models/<name>/tris.md2` shown in hand; no name:
// the game's again), over `out`. `held` must outlive the console (a game's static list).
void add_gun_commands(ge::console::Console& con, ViewSettings& out,
                      std::span<const std::string_view> held);

// The player's view-model cvars, bound to `out`.
void add_view_cvars(ge::console::Cvars& cvars, ViewSettings& out);

// The row `look` is placed by under `settings`: `base` with the weapon's offset moved by the
// player's, the lens and the sway's share.
vm::PlaceRow held_row(const WeaponLook& look, const ViewSettings& settings,
                      const vm::PlaceRow& base = weapon_row());

// The row a model authored at the eye is placed by under `settings`: the classic row with no
// offset but the player's (r_viewmodel_x..z), the lens and the sway's share (r_viewmodel_center
// does not move it: such a model is where its game holds it).
vm::PlaceRow eye_row(const ViewSettings& settings);

struct Hand {
  Weapon held = Weapon::shotgun;    // in the hand now
  Weapon wanted = Weapon::shotgun;  // the game's
  bool fresh = true;
  vm::PlaceState place;
  double flash_left = 0;  // s of the last shot's light still to fade
  double fire_t = -1;     // s into the `fire` clip (-1: at rest)
  int shot_frame = -1;  // a clip stepped a frame a shot: the frame of the clip the last shot is on
  int shot_from = 0;    // ... and the model's frame it is drawn from while it turns (0: rest)
  int barrel = -1;      // the barrel the last shot left from (-1: the one muzzle)
  // Drawn between frames (ViewSettings::lerp): the frame a played or held clip ended on and the
  // time since, while it settles back to rest.
  int settle_from = 0;
  double settle_t = -1;
  bool spent = false;    // fired since it was last loaded
  double still_t = 0;    // s since its fire clip ended
  double reload_t = -1;  // s into the `reload` clip (-1: not loading)
  int take = 0;          // the `fire` clip's take the last shot plays (a swing of two)
  // THE HOOK of a weapon with a `catch` clip (kCatchClip): whether it is out, and s into the
  // clip that shows it (`fire` while it is out, `catch` as it comes home; -1: home, at rest).
  bool hook_out = false;
  double hook_t = -1;
  ge::core::Rng takes = ge::core::make_rng(0x5a1e);  // picks a take when the game does not say
  // The models are a classic game's own (GameAdapter::held_weapons), authored at the eye: placed
  // by `eye_row`, never on a look's offset.
  bool at_eye = false;
  // Our own weapons among them (a bit each, by the weapon's index), where `cr_items se` gives a
  // game some of ours and keeps the rest (client/held/own_held.hpp): each held on its own look's
  // offset, playing its own fire, as when the whole set is ours.
  uint32_t ours = 0;
  bool is_ours(Weapon w) const {
    const auto k = static_cast<uint32_t>(w);
    return !at_eye || (k < 32 && ((ours >> k) & 1u) != 0);
  }
  // The looks ours are held by, where a game's weapons are not our first eight in their order
  // (Quake II's, Quake III Arena's): one a weapon, by its index. Empty: `weapon_look`'s.
  std::span<const WeaponLook* const> looks;
  // A shot came during the switch: the new weapon is coming up `r_viewmodel_switch_fire` times
  // faster until it is all the way up.
  bool rushed = false;
};

struct HandInput {
  vm::PlaceInput place;  // the look and the stride (its `shot` and `lowered` are the hand's)
  Weapon weapon = Weapon::shotgun;  // the game's weapon
  bool fired = false;               // a shot of it this frame
  int fire_frame = 0;  // the model's frame the game says the shot starts on (0: not said)
  bool dead = false;   // the player is dead: the weapon sinks out of view (kDeathLowerS)
  // How much of the holder's breath the weapon shows (0..1): 0 the breath held under water, eased
  // in and out with the head's (client/figures/own_body.hpp's `OwnBreath::air`).
  double air = 1;
  bool q2 = false;  // the weapon is Quake II's (its looks: q2_weapon_look)
  // The game sends the gun's own sway (`place.game_turn`, `place.game_shift_m`): ours, the lag
  // behind a turn and the swing across, is set aside so it is not swayed twice.
  bool game_sway = false;
  // The weapon is Quake's, whichever game's rules hold it: in the classic look it is
  // lifted along the world's up and keeps the world's roll (ViewSettings::classic_lift).
  bool quake = false;
  // The game's rules load its weapons: the `reload` clip is drawn at the share `reload` of its run
  // (0..1; below 0: not loading), and the hand starts none of its own.
  bool rules_reload = false;
  double reload = -1;
  // The hook of a grapple in this hand is out, and how its reel turns: 1 paying out, 0 still, -1
  // winding him in.
  bool hook_out = false;
  double hook_runs = 0;
};

struct HandFrame {
  Weapon weapon = Weapon::shotgun;  // the model to draw
  int lit = -1;  // the row of the held set drawn in its place while it burns (-1: its own model)
  vm::Placement placement;
  bool drawn = true;             // r_viewmodel, and not all the way down
  bool switching = false;        // the hand is between weapons
  bool rushed = false;           // ... and a shot is rushing the new one up
  bool flashing = false;         // `flash` is lit
  vm::PointLight flash;          // the shot's light, world (its intensity faded)
  int frame_a = 0, frame_b = 0;  // the model's frames to draw, blended by `frame_t`
  double frame_t = 0;
  double lowered = 0;                // how far put away, 0 up .. 1 out of view
  bool hands = true;                 // draw the hands holding it (r_viewmodel_hands)
  bool fired = false;                // a shot left the muzzle this frame
  double muzzle_at[3] = {0, 0, 0};   // the barrel's tip, world, m
  double muzzle_dir[3] = {0, 0, 1};  // the way it points, world, unit
  double muzzle_up[3] = {0, 1, 0};   // the gun's up, square to it
  bool pair = false;                 // a gun of two barrels: both their tips, world, m
  double barrels_at[2][3] = {};
  // A gun with an arc across its prongs (HeldModel::arc_ends): its two ends, world, m.
  bool arc = false;
  double arc_from[3] = {0, 0, 0}, arc_to[3] = {0, 0, 0};
  // How far it has turned to clear glass, and how far that falters (render's HeldDraw::cloak).
  float cloak = 0, cloak_falter = 0;
  float opacity = 1;  // the share drawn: below 1 a see-through ghost (the quick weapon's preview)
};

// One display frame of `dt` s seen through `view`. `models` is load_weapon_models's set (the
// muzzle the flash stands at); `motion` the comfort scale.
HandFrame step_hand(Hand& hand, const HandInput& in, const ViewSettings& settings,
                    std::span<const vm::HeldModel> models, const ge::camera::Pose& view, double dt,
                    double motion = 1.0);

// THE HOOK: a weapon whose model has a `catch` clip throws one and gets it back. No shot plays
// it: `in.hook_out` does. Thrown from the hand, `fire` runs from its start; from kHookThrownS on it
// is a step of the reel that ends as it began, played over and over as the reel turns
// (`in.hook_runs`) for as long as the hook is out; then `catch` once.
inline constexpr double kHookThrownS = 0.20;  // s into `fire` (content/models/view/grapple's kLoop)
void step_hook(Hand& hand, const vm::HeldModel& m, const HandInput& in, double dt, HandFrame& f);

// The `reload` clip on the frames `f` draws, for a hand at rest (above); `step_hand` steps it.
void step_reload(Hand& hand, const vm::HeldModel& m, bool may, double dt, HandFrame& f);
// ... at the share `share` (0..1) of its run, where the game's rules time it.
void show_reload(const vm::HeldModel& m, double share, HandFrame& f);

// The muzzle and the arc of `f` (world) found for the frames `f` now draws: `step_hand` ends on
// it, and a caller that then gives `f` the game's own frames (a classic set's, sent by its rules
// or read from a recording) calls it again, so a beam leaves the barrel where the gun is drawn
// (a model's first frame may hold the gun below the picture: the start of its raise). It holds
// the idle run first (`hold_idle`).
void aim_hand(const Hand& hand, const ViewSettings& settings, std::span<const vm::HeldModel> models,
              const ge::camera::Pose& view, HandFrame& f);

// THE IDLE RUN HELD (r_viewmodel_idle 0): a model with an `idle` clip (Quake II's weapons, which
// fidget at rest) is drawn on the clip's first frame wherever the game has it in that run.
void hold_idle(const vm::HeldModel& model, const ViewSettings& s, HandFrame& f);

}  // namespace shooters_edge::view
