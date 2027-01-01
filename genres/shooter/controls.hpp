// THE PLAYER'S HANDS: one frame's keys and mouse as the view's turn and the command the listen
// server runs. The keys are the console's binds (`bind w +forward`): `add_control_cvars` registers
// the moves as buttons (+forward, +back, +moveleft, +moveright, +moveup, +movedown, +jump, +attack,
// +speed, +strafe, +left, +right, +use (the use button, kButtonUse; a tap between two commands
// still sent), +attack2: the quick weapon's second key, quick_fire.hpp; +rjump
// and +rrjump: the rocket jump helpers, a press asking the server for one rocket jump, down or
// back, with the jump in the same command: shooter/rjump_assist.hpp).
// A game adds its own words (a mod's `impulse <n>`), its default keys and the quick weapon's and
// weapon groups' settings beside them.
//
// - `button_moves` reads the buttons (the window); `key_moves` reads the default keys straight off
//   the input state (a scripted session, a test), so a session's frames make the same commands on
//   any machine whatever the player bound.
// - `read_controls` makes the command: each key asks for its speed (`cl_forwardspeed`,
//   `cl_backspeed`, `cl_sidespeed`, `cl_upspeed`), times `cl_movespeedkey` running; `cl_run` on
//   (the default) runs and +speed, bound to no key, walks; the other way round with it off; the
//   server caps what it is asked. With +klook held the forward and back keys look instead. With
//   `freelook` off and +mlook not held the mouse's up and down moves you (`m_forward`) instead of
//   looking. The left button fires.
// - `turn_view`: raw mouse counts, shaped by `m_filter` and `m_accel` (mouse_feel.hpp), turn the
//   view (`sensitivity` times `m_yaw` degrees a count sideways, times `m_pitch` up and down, as a
//   classic config writes them; `m_invert` flips the pitch), the pitch held within `pitch_limit`;
//   +left and +right turn at `cl_yawspeed`; with +strafe held (or `lookstrafe` on) the mouse's
//   sideways counts sidestep instead of turning; +lookup and +lookdown (and +klook's move keys)
//   pitch at `cl_pitchspeed`; +speed held turns the keys `cl_anglespeedkey` times faster;
//   `centerview` levels the pitch.
// - `lookspring`: while it is on, a player who looks by keys (`freelook` off, +mlook not held)
//   and moves on the ground has his pitch drift to the program's ideal pitch (`spring_view`: level
//   ground centres it, a slope tilts it down or up the way he goes, at `kSpringSpeed` degrees a
//   second). A mouse-look player's pitch never drifts (Quake II's own config turns lookspring on).
// - `aim_turn_view`: a player the server's aim help helps sees his view turn toward the player a
//   shot was bent onto while he fires, and back to his own aim after (`cl_aimhelp_turn`, on by
//   default; shooter/aim_turn.hpp), so his recording looks like his own aim.
//
// ge:summary Any shooter's keys and mouse: the move buttons, mouse look, cl_run, lookspring
// ge:keywords controls keys mouse-look raw-mouse sensitivity invert wasd jump fire read_controls
// ge:keywords turn_view move-cmd m_invert lookspring spring_view ideal-pitch always-run cl_run
// ge:keywords use-button lookstrafe attack2 buttons forward attack speed strafe key_moves
// ge:keywords movedown moveup
// ge:keywords m_release mouse-capture cl_yawspeed add_control_cvars cl_forwardspeed
// ge:keywords cl_backspeed cl_sidespeed cl_upspeed cl_movespeedkey cl_anglespeedkey cl_pitchspeed
// ge:keywords freelook mlook klook lookup lookdown centerview force_centerview m_forward m_side use
// ge:keywords pitch-drift drift_pitch v_centermove v_centerspeed
// ge:keywords zoom zoom-key m_autosens autosens auto_sens
// ge:keywords hold-or-toggle key-toggle cl_crouch_toggle cl_walk_toggle cl_zoom_toggle stand_keys
// ge:keywords scope zoom_in zoom_out zoom_lens_now zoom-steps
// ge:skill input shooter
// ge:test tests/shooters_edge_listen_test.cpp tests/shooter_key_toggles_test.cpp
#pragma once

#include <string>

#include "console/console.hpp"
#include "input/mouse_capture.hpp"
#include "input/state.hpp"
#include "shooter/aim_turn.hpp"
#include "shooter/lens.hpp"
#include "shooter/mouse_feel.hpp"
#include "shooter/pmove.hpp"

namespace ge::shooter {

// The console's buttons the moves are read from (null until `add_cvars` registers them).
struct ControlButtons {
  console::Button *forward = nullptr, *back = nullptr, *moveleft = nullptr, *moveright = nullptr,
                  *moveup = nullptr, *movedown = nullptr, *jump = nullptr, *attack = nullptr,
                  *speed = nullptr, *strafe = nullptr, *left = nullptr, *right = nullptr,
                  *attack2 = nullptr;
  console::Button* use = nullptr;  // +use: the use button (a server's game may act on it)
  // Looking by key: +lookup, +lookdown (cl_pitchspeed), +klook (the move keys look), +mlook (the
  // mouse looks up and down with freelook off).
  console::Button *lookup = nullptr, *lookdown = nullptr, *klook = nullptr, *mlook = nullptr;
  bool center = false;      // `centerview` asked: the pitch levelled on the next turn
  bool mlook_held = false;  // +mlook as the last `button_moves` read it (its release springs)
  // The rocket jump helpers (server/rjump_rules.hpp): a press asks once, with a jump.
  console::Button *rjump = nullptr, *rrjump = nullptr;
  int impulse = 0;  // the last `impulse <n>` not yet sent (0 none)
};

// +zoom's lens unless a game sets its own, degrees across at 4:3, at once (no easing).
inline constexpr double kZoomFov = 35;
// The zoom key's further steps (`zoom_in` while it is held): three more, down to this view. A game
// whose own zoomed view is narrower already has none.
inline constexpr double kZoomNarrowest = 10;
inline constexpr int kZoomSteps = 4;

// HOLD OR TOGGLE (`cl_crouch_toggle`, `cl_walk_toggle`, `cl_zoom_toggle`, each off as the games
// shipped): with a key's setting on, a press puts the crouch, the walk or the zoom on and the next
// press takes it off. The moves read as if the key were held for that time, so the command a
// server gets is the one a held key makes. What is on is let go of when the player dies or only
// watches, when a level starts, when the menu or the console takes the keys (`release_buttons`)
// and when its setting goes back to hold; a jump lets go of the crouch, which would hold him down.
// Where the key does not crouch (`KeyFooting::crouches`) it swims or flies down, always by
// holding.
struct KeyFooting {
  bool plays = true;      // alive, in a game of his own or joined, not watching one
  bool crouches = false;  // +movedown crouches him now: a body that can, not swimming
  int level = 0;          // another number for each level begun
};
struct KeyToggles {
  bool crouch = false, walk = false, zoom = false;           // the settings
  bool crouch_on = false, walk_on = false, zoom_on = false;  // what a press put on
  KeyFooting footing;                                        // as `stand_keys` last said
};

struct Controls {
  double sensitivity = 3;  // the mouse's speed, a classic config's number (`yaw_per_count`)
  double m_yaw = 0.022;    // degrees a count at sensitivity 1, sideways
  double m_pitch = 0.022;  // the same up and down
  bool invert = false;
  bool lookspring = false;
  bool run = true;               // cl_run: run without +speed (+speed walks)
  bool lookstrafe = false;       // the mouse's sideways counts sidestep, not turn
  double yaw_speed = 140;        // cl_yawspeed: +left and +right, degrees a second
  double pitch_speed = 150;      // cl_pitchspeed: +lookup, +lookdown and +klook, degrees a second
  double angle_speed_key = 1.5;  // cl_anglespeedkey: the turn keys' rate times this with +speed
  bool freelook = true;          // the mouse always looks up and down (else only with +mlook)
  double m_forward = 1;          // the mouse's up and down moves you, freelook off: units a count
  float pitch_limit = 89;        // degrees up or down
  // The speeds the keys ask for, units/s, walking (cl_forwardspeed, cl_backspeed, cl_sidespeed,
  // cl_upspeed); running asks for them times cl_movespeedkey. The server caps them.
  int forward_speed = 400;
  int back_speed = 400;
  int side_speed = 400;
  int up_speed = 400;
  double move_speed_key = 2;
  // Above 0, what a whole key asks for running, walking half of it, whatever those speeds say: a
  // game whose commands carry the share of a key and no speed (Quake III Arena).
  int whole_key = 0;
  double m_side = 0.8;   // m_side: the mouse's sideways counts as sidestep, units a count
  bool aim_turn = true;  // cl_aimhelp_turn: the view turns onto the aim help's bend
  // m_release: what takes the pointer back from the look (input::Release's bits)
  uint32_t mouse_release = input::kReleaseDefault;
  ControlButtons buttons;
  // The move and turn keys count the share of each read's time they were held (Moves::part, read
  // off each button's edges at their own times), so a tap shorter than a frame moves by its length
  // and a key let go mid-frame moves part of it; off (the default), a key held at the read moves
  // whole. `parts_read_ns` is the last read's time on the console's steady clock.
  bool held_parts = false;
  int64_t parts_read_ns = 0;
  // A frame PLAYED BACK (recorded controls): when its keys were fed, on that clock, and how long
  // the frame was as recorded, which its shares are of however long it takes here. 0: a live frame.
  int64_t played_at_ns = 0, played_long_ns = 0;
  std::array<bool, 10> parts_down{};  // which of those keys the last read found held
  // How long before the last read a key it found held counts from: after a played read a second,
  // so that one let go at a recorded time before that read is still told by how long.
  int64_t parts_back_ns = 0;
  // m_filter, m_accel and its kin, m_raw (mouse_feel.hpp); the filter's memory changes as the
  // view turns, so it is the one part a turn writes.
  mutable MouseFeel mouse;
  // +zoom held: the lens narrowed to `zoom_lens` and the sensitivity scaled by it over the lens it
  // had; -zoom puts back both values as they were (their text kept here). A game may set its own
  // zoomed lens (Quake III Arena's `cg_zoomfov`); every other keeps kZoomFov.
  double zoom_lens = kZoomFov;
  // What the held weapon or the player's glass looks through (lens.hpp), set by the game while it
  // is in hand: +zoom then looks through it instead of the key's own lens. Null: the key's.
  const Lens* scope = nullptr;
  // `zoom_in` and `zoom_out` step the lens while it is up; every +zoom starts at its widest view.
  struct Zoomed {
    bool on = false;
    std::string fov, sensitivity;
    int step = 0;
  } zoom;
  KeyToggles toggles;
  console::Cvars* cvars = nullptr;  // the console's settings, for the zoom let go (let_go_keys)
  mutable double lens_s = 0;        // how long the scope was up: its drift's clock (turn_view)
  // m_autosens: the mouse slowed (or sped) by the lens: 0 off; 90..179 the lens it is tuned at,
  // degrees across at 4:3; any other value tunes it at 90. `lens_fov` is the view's `fov` (0:
  // the rig's 90), set by the window; without it the lens is 90.
  double autosens = 0;
  const double* lens_fov = nullptr;
  double center_move = 0.15;  // v_centermove: seconds of running forward that start the drift
  double center_speed = 500;  // v_centerspeed: the drift's speed-up, degrees a second each second
};

// The lens +zoom looks through now: the scope in hand, else the key's own from `zoom_lens`.
Lens zoom_lens_now(const Controls& c);

// m_autosens's scale on the mouse's counts: across, the lens over the tuned one in degrees; up and
// down, the lens's height at 4:3 over the tuned one's. Both 1 when `autosens` is 0.
struct AutoSens {
  double x = 1, y = 1;
};
AutoSens auto_sens(const Controls& c);

// One frame's moves: what is held, and the impulse asked for.
struct Moves {
  bool forward = false, back = false, moveleft = false, moveright = false;
  bool moveup = false, movedown = false;  // swim up and down; down crouches where the move ducks
  bool jump = false, attack = false, speed = false, strafe = false;
  bool attack2 = false;  // the second fire key (quick_fire.hpp); a plain attack where unread
  bool use = false;      // +use held, or tapped since the last command (kButtonUse)
  bool left = false, right = false;  // turning
  bool lookup = false, lookdown = false, klook = false, mlook = false;
  bool center = false;  // `centerview`: level the pitch
  int impulse = 0;
  bool caught = false;  // the keys are a console's, a menu's or a chat line's: none held
  // HELD PARTS (`Controls::held_parts`): the share of the time since the last read each move and
  // turn key was held, 0..1, a key tapped and let go between two reads counting for its true
  // length; 1 each where a game does not count them (a key held reads whole).
  struct Parts {
    float forward = 1, back = 1, moveleft = 1, moveright = 1, moveup = 1, movedown = 1;
    float left = 1, right = 1, lookup = 1, lookdown = 1;
  } part{};
};

// The aim help's turn (shooter/aim_turn.hpp) for one frame, when `cl_aimhelp_turn` is on: the
// view moved toward the player the server last bent a shot onto (`target_at` his middle, null when
// gone), and back once the attack is let go; off, any turn left is given back at once.
void aim_turn_view(const Controls& c, AimTurn& turn, Vec3f& view, Vec3f eye, const Vec3f* target_at,
                   bool attack, double dt);

inline constexpr double kSpringSpeed = 90;  // degrees a second the lookspring drifts the pitch

// The cvars `sensitivity`, `m_yaw`, `m_pitch`, `m_autosens`, `m_invert`, `lookspring`,
// `cl_aimhelp_turn`, `cl_run`, `lookstrafe`, `m_release`, `cl_yawspeed`, `cl_pitchspeed`,
// `cl_anglespeedkey`, `freelook`, `m_forward` and the keys' speeds (`cl_forwardspeed`,
// `cl_backspeed`, `cl_sidespeed`, `cl_upspeed`, `cl_movespeedkey`) and the mouse's feel
// (mouse_feel.hpp) over `c`, the moves' buttons into `c.buttons` and the commands `centerview` and
// `force_centerview` (`c` must outlive `con`).
void add_control_cvars(console::Console& con, Controls& c);

// Degrees the view turns a raw count sideways (`sensitivity` times `m_yaw`). A `sensitivity` under
// 0.5 is read as degrees a count itself, the window's own saves before it took a classic
// config's number.
double yaw_per_count(const Controls& c);
// The same up and down (`m_pitch`).
double pitch_per_count(const Controls& c);
// The degrees a count turns the view to the right and down with everything in force (the lens,
// m_invert), as `turn_view` turns it with no m_accel; 0 on an axis the mouse moves him by instead
// (+strafe, `lookstrafe`, `freelook` off).
struct MouseDegrees {
  double right = 0, down = 0;
};
MouseDegrees mouse_degrees(const Controls& c);

// The moves the buttons hold; the impulse waiting is taken. Letting +mlook go with `lookspring`
// on and `freelook` off levels the pitch (`center`), as `centerview` does. With `held_parts`, each
// move and turn key's share of the time since the last read (at `now_ns` on
// `console::steady_now_ns`'s clock; 0: now), a key held for any of it reading as down.
Moves button_moves(Controls& c, int64_t now_ns = 0);
// What the player stands on and in now, told before each frame's `button_moves` (KeyToggles).
void stand_keys(Controls& c, const KeyFooting& now);
// Every toggled key let go: the crouch, the walk, and the zoom with its view and mouse put back.
void let_go_keys(Controls& c);
// Every button let go, toggled ones too (the menu or the console took the keys).
void release_buttons(Controls& c);
// The moves the default keys make, read off the input state: W A S D, SPACE, the left button,
// 1..8 and the wheel.
Moves key_moves(const input::InputState& in);

// The view (degrees: pitch down positive, yaw) turned by this frame's mouse and turn keys over
// `dt` s.
void turn_view(const input::InputState& in, const Moves& m, const Controls& c, double dt,
               Vec3f& view);
// The same with the default keys (key_moves) and no turn keys.
void turn_view(const input::InputState& in, const Controls& c, Vec3f& view);

// The pitch drifted toward `ideal` (degrees) for `dt` s when `lookspring` is on, the player on
// the ground and moving (`cmd`), the mouse not looking (`freelook` off and +mlook not held: a
// mouse-look player's pitch is never pulled, whatever a game's default config sets) and not
// pitching the view this frame.
void spring_view(const input::InputState& in, const Controls& c, bool on_ground, const MoveCmd& cmd,
                 float ideal, double dt, Vec3f& view);

// THE PITCH DRIFT of a keyboard player on the ground (`drift_pitch`): his pitch drifts toward the
// program's ideal pitch, from rest and faster by `v_centerspeed` each second, until it is there.
// Looking up or down by key, or with the mouse (freelook or +mlook held), stops it; it starts again
// on `centerview`, on letting +mlook go with lookspring on, or after running forward at full speed
// for `v_centermove`. In the air or in noclip it rests.
struct PitchDrift {
  bool still = false;  // stopped by a hand on the pitch
  double run_s = 0;    // how long he has run forward at full speed while still
  double speed = 0;    // degrees a second now
  bool mlook_held = false;
};
void drift_pitch(const Moves& m, const Controls& c, PitchDrift& d, bool on_ground, bool noclip,
                 const MoveCmd& cmd, float ideal, double dt, Vec3f& view);

// The command `m` makes (no length, no angles: the server's frame and the view give those); the
// mouse's sideways counts sidestep when +strafe or `lookstrafe` says so. An impulse is in
// `cmd.impulse` (0 none).
MoveCmd read_controls(const Moves& m, const input::InputState& in, const Controls& c);
// The same with the default keys (key_moves).
MoveCmd read_controls(const input::InputState& in, const Controls& c);

}  // namespace ge::shooter
