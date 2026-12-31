// THE WEAPON IN THE PLAYER'S HAND, frame by frame: the game's held weapon (view/hand.hpp's hand,
// the switch, the shot's kick and flash) driven by what the listen server says. Presentation only:
// it reads the player's entity and writes nothing back.
//
// - THE SET (`load_held_set`): a classic game's own weapons from its files when one is loaded,
//   Shooter's Edge's own otherwise; never the one standing in for the other.
// - THE WEAPON is the one the HUD shows (view.hpp's `status_of`; the HUD's order is the hand's).
// - A SHOT is the mod's `attack_finished` moved past the server's time: a weapon that fires sets
//   it to its refire ahead, and a spawn sets it to now, so a spawn is never taken for a shot.
// - THE PLACE: the eye's look, the speed along the ground and whether the player stands on it (the
//   stride's clock runs while he walks), from the view and the player's state.
// - A RECORDING OR A JOINED SERVER (`step_demo_held`): a classic set's frame is the one the server
//   sent (the player's weapon frame), drawn from the last over a classic frame's fixed tenth of
//   a second (model_lerp.hpp's `track_frame` with `kFrameSpan`, never the measured gap between
//   updates, which a recording's own rate makes uneven) under `ViewSettings::lerp`; a frame the
//   model lacks is rest. Quake II's hand is drawn the same way.
//
// ge:summary The weapon in hand: whose set, which one, a shot, the look, the stride
// ge:keywords held-weapon hand step_held attack_finished shot weapon-switch viewmodel stride
// ge:keywords load_held_set classic-weapons game-weapons gun-model whole_drawn gun_look
// ge:skill shooter render
// ge:test tests/shooters_edge_listen_test.cpp
#pragma once

#include <span>

#include <string>
#include <string_view>
#include <vector>

#include "render/view.hpp"
#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_eyes.hpp"
#include "shooters_edge/client/figures/model_lerp.hpp"
#include "shooters_edge/client/held/held_cloak.hpp"
#include "shooters_edge/client/held/held_hook.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/view/hand.hpp"

namespace shooters_edge::client {

// Quake II's server's sway on the held weapon into `in` (its `game_sway` on): `gun_angles`
// degrees (pitch down, yaw left, roll right side down) as the hand's turn, `gun_offset` units
// along the world's axes as its shift along the view of `view_angles` (degrees).
void q2_gun_sway(ge::shooter::Vec3f gun_angles, ge::shooter::Vec3f gun_offset,
                 ge::shooter::Vec3f view_angles, view::HandInput& in);

// Quake II's sway as drawn: the rules work it out once a server frame (ten a second), so the hand
// moves from the sway it showed to the new one over a frame's time (`kFrameSpan`), never in steps.
// That alone is a line with a corner at every server frame; `round` eases the hand after it
// (a critically damped follow, `kSwayFollow`), so the corners are gone too.
struct SwayTrack {
  ge::shooter::Vec3f from_angles, from_offset;  // what was shown when the sway last changed,
  ge::shooter::Vec3f to_angles, to_offset;      // and the sway it moves to
  double at = -1;                               // when it changed, s (-1: none seen yet)
  float eased[6] = {}, speed[6] = {};           // the rounded sway (angles, offset) and its rate
  double eased_at = -1;                         // when it was last stepped, s (-1: not yet)
};
inline constexpr double kSwayFollow = 40;  // the rounded sway's follow, rad/s
// The sway to draw at `t` (s) for the server's `gun_angles` and `gun_offset`, written back into
// them: the first one as it is, a changed one reached `kFrameSpan` after it came; with `round`,
// eased after that line.
void sway_between(SwayTrack& s, ge::shooter::Vec3f& gun_angles, ge::shooter::Vec3f& gun_offset,
                  double t, bool round = false);

// The speed along the ground (m/s) the stride's clock runs above.
inline constexpr double kWalking = 0.5;

// A level's first weapon (`start_drawn`): the one in the hand as the level begins, until its raise
// has played.
struct StartHand {
  int weapon = -1;  // which it is (-1: none seen yet)
  bool up = false;  // its raise is over, or another weapon was taken up
};

struct HeldState {
  view::Hand hand;
  float attack_finished = 0;  // the last frame's
  double stride_s = 0;        // the stride's clock, s
  int shots = 0;              // shots seen
  bool shown = false;         // the last frame drew a weapon (a dead recorder's sinks from it)
  // A recording's or a joined server's weapon frame (a classic set's), drawn between its changes.
  FrameTrack recorded;
  int recorded_weapon = -1;  // the weapon `recorded` is of
  SwayTrack sway;            // Quake II's sway drawn between the server's frames
  // Whose frames a whole view model of Quake II's is sent (arms_kick.hpp): Quake's are drawn as
  // its rest and fire run.
  WholeFrames whole;
  StartHand start;  // the level's first weapon, already up (`start_drawn`)
  // A frame other than 0 has come: the frames rule the drawn weapon (until then the hand plays
  // its own shots, as under rules that never animate it).
  bool frames_live = false;
  int last_frame = -1;       // the weapon frame last step (our own set's shots are its changes)
  int own_shots = -1;        // DemoState::own_shots last step (-1: not yet seen)
  double shot_at = -1;       // DemoState::fired of the player last step (-1: not yet seen)
  int64_t frames_read = -1;  // DemoState::frames last step: its sounds are new only once
  int q2_frame = -1;         // Quake II's hand's frame last step (a shot on passing one)
  bool q2_firing = false;    // and whether it was firing then,
  int q2_weapon = -1;        // with which weapon
  // A weapon the hand holds in place of the game's (a `view::Weapon` index; -1 the game's): the
  // quick weapon's preview (quick_fire.hpp). Its shots are the game's weapon's only when the two
  // are the same.
  int show = -1;
  // A recording played back (not a joined server), and the weapon it last fired and whose
  // (r_viewmodel_lastfired: shown while the player idles; -1 none).
  bool recording = false;
  int last_fired = -1, last_fired_player = -1;
  HeldHook hook;    // our grapple, while his hook is out (held_hook.hpp)
  HeldCloak cloak;  // glass while the player is unseen (held_cloak.hpp)
};

// The held weapons the window draws into `out`. With a classic game's folder open (`files`), only
// that game's own (`game.held_weapons`): when its files lack one, no weapon is drawn and the line
// says why, never Shooter's Edge's own in its place (a classic game is played with its own
// things alone). Without one, Shooter's Edge's own set from the first of `dirs` that holds it.
// True when the set is the game's (authored at the eye: HeldState's `hand.at_eye`).
bool load_held_set(const GameAdapter& game, const SearchPath& files,
                   std::span<const std::string> dirs, std::vector<ge::viewmodel::HeldModel>& out);

// The frame to draw of a whole view model (one resting past frame 0, its raise first) sent
// `frame`: its own frame from Quake II's hand, or Quake's frames as its rest and fire run
// (arms_kick.hpp's `WholeFrames`). Any other model's frame as sent.
int whole_drawn(const ge::viewmodel::HeldModel& m, WholeFrames& w, int frame, double t);

// The frame to draw of `weapon`'s whole view model on frame `frame` where Quake's rules hold Quake
// II's weapons: a level begins with the weapon up, as Quake's own do, so the raise the rules play
// for its first weapon (a shotgun's is a pump of its action) is drawn at rest. Its shots wait for
// the raise all the same, and every weapon taken up after it is raised.
int start_drawn(const ge::viewmodel::HeldModel& m, StartHand& s, int weapon, int frame);

// The developer's look (`gun_next`, `gun_prev`): the frame asked shown still, held to the model's.
void gun_look(const view::ViewSettings& s, std::span<const ge::viewmodel::HeldModel> models,
              view::HandFrame& f);

// Our grapple in `in`'s hand while his hook is out (held_hook.hpp); `shot`: the game's weapon fired
// this frame, which puts it back in the picture. Every hand asks it once `in` has the game's
// weapon.
void hold_hook(HeldState& s, bool shot, double t, view::HandInput& in);

// The hand after the wall frame of `dt` s at time `t` s, frame_view having brought `v` up to date.
// `models` is load_weapon_models's set (none: the hand still switches and kicks, with no flash).
view::HandFrame step_held(const Listen& l, const ViewState& v, HeldState& s,
                          const view::ViewSettings& settings,
                          std::span<const ge::viewmodel::HeldModel> models, double t, double dt);

// A Quake mission pack's own weapon by its view model's name (`weaponmodel`, a recording's view
// model): its place in a held set of `held` models that carries the packs' after the eight
// (profiles' pack_held_weapons, view::kPackKinds); -1 for any other name or set. The weapon bits
// do not say it: the packs reuse the base game's bits for their own guns. `ours`: the set held is
// our own (`own_pack_place`).
int pack_held_weapon(std::string_view model, size_t held, bool ours = false);

// Quake's packs' guns that need a model of ours past the eight (own_held.hpp's set).
using ge::classic::kOwnPackGuns;

// Where ours for the `pack`th of Quake's packs' guns (kOwnInQ1Packs) stands in our set of `held`.
int own_pack_place(size_t pack, size_t held);

// The hand in a recorded game whose frame is `frame` (timedemo.hpp's demo_view): the weapon the
// recording's HUD shows at the view's eye and look; not drawn while the recorder holds no view
// model (a spectator) or the level has ended; when the recorder dies, the weapon sinks out of view.
// `walk` (the view's eyes over the stream: its speed, footing and bob) bobs and swings the weapon
// as on a map played here (v_bob, r_viewmodel_sway); null: it stands still.
view::HandFrame step_demo_held(const DemoState& s, HeldState& h, const view::ViewSettings& settings,
                               std::span<const ge::viewmodel::HeldModel> models,
                               const ge::render::FrameView& frame, double t, double dt,
                               const DemoEyes* walk = nullptr);

}  // namespace shooters_edge::client
