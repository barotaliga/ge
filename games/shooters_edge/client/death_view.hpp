// THE DEATH CAMERA (v_deathcam), in every game and every mode (a map played here, a joined server,
// a demo, TV, a demo's video): when the player whose eyes the view is dies, the eye moves smoothly
// to his HEAD and rides it (engine/camera/head_view.hpp).
//
// - THE HEAD: his limp body's head bone (v_ragdoll, `ragdoll_head`: the eye a little out of the
//   face); gibbed, his entity is his head (a figure that wears a model no body falls as: Quake's
//   head, Quake II's skull), its origin with the classic view's 8 units over it turned with it:
//   its angles' turn where its server turns it, else a tumble of its own by how fast it flies
//   (a player's body is moved by the player move, which spins nothing).
//   Until one is there (the frame he dies, v_ragdoll 0 and not gibbed) the classic death view.
// - `v_deathcam 1`: the eye rides the head, the view stays level and turns steadily toward his
//   body (its centre of mass) or, gibbed, toward where he died.
// - `v_deathcam 2`: the view held at death turns with the head: it rolls and tumbles with the body
//   or the flying head.
// - His own body is drawn while the camera rides its head (`death_view_draws_own`): the classic
//   view never draws it, and the ragdoll is made from what is drawn. A head the camera is inside is
//   not drawn.
//
// ge:summary The death camera (v_deathcam): the eye eased onto your head, level or tumbling with it
// ge:keywords v_deathcam death-camera deathcam head gib ragdoll head-view tumble dead-view
// ge:keywords death_view death_view_draws_own own-body ragdoll_head
// ge:skill camera shooter
// ge:test tests/shooters_edge_death_view_test.cpp
#pragma once

#include "camera/head_view.hpp"
#include "ragdoll/head.hpp"
#include "render/view.hpp"
#include "shooters_edge/client/ragdolls.hpp"
#include "shooters_edge/client/world_models.hpp"
#include "shooters_edge/client/world_things.hpp"

namespace shooters_edge::client {

inline constexpr float kHeadEyeUnits = 8;  // a head's eye over its origin (the classic view's)

struct DeathView {
  bool active = false;
  bool gib = false;  // riding a head entity, not a body's head bone
  int entity = 0;
  double t = 0;
  ge::camera::HeadView head;
  ge::core::Quat born{0, 0, 0, 1};  // the head entity's turn when the camera took it
  ge::core::Vec3 died{0, 0, 0};     // the eye when the camera first took a head, world m
  ge::camera::HeadAxes last;        // the last view it gave
  // Where a game that draws its own figures last drew his head (FxFrame::own_head points here).
  ThingsHead drawn;
  // A head its server does not turn (a player's body is moved by the player move, which spins
  // nothing): its own tumble, from how fast it flies.
  ge::core::Vec3 head_at{0, 0, 0};    // where it was last frame, world m
  ge::core::Vec3 spin{0, 0, 0};       // rad/s about each world axis
  ge::core::Quat tumble{0, 0, 0, 1};  // turned since the camera took it
  bool turned = false;  // its own angles have turned since: they are its turn from then on
};

// The flying head's own tumble: `kHeadSpinPerMs` rad/s for each m/s it flies, at most
// `kHeadSpinMost`, about the axis its flight rolls it; it dies away by `kHeadSpinStopPerS` a
// second once it lies (slower than `kHeadLyingMs`).
inline constexpr double kHeadSpinPerMs = 1.5, kHeadSpinMost = 12, kHeadSpinStopPerS = 6;
inline constexpr double kHeadLyingMs = 0.5;

// What the death camera rides this frame: `entity` (the player whose eyes the view is), `own` his
// entity as placed this frame (null: not placed), the models (to tell a head from a body) and the
// limp bodies (null: none).
struct DeathScene {
  int entity = 0;
  bool dead = false;
  const Placed* own = nullptr;
  const WorldModels* models = nullptr;
  const Ragdolls* ragdolls = nullptr;
  // A game that draws its own figures (Quake III Arena's): where it last drew his head
  // (`DeathView::drawn`, through FxFrame::own_head); null: none.
  const ThingsHead* things = nullptr;
};

// v_deathcam: where `entity`'s limp body's head is (world m): an eye on its head bone, set a
// share of the head's girth out toward the face so it looks out of it, the head's turn since death
// and the body's centre of mass. False: no body for it.
struct RagdollHead {
  ge::core::Vec3 eye{0, 0, 0}, centre{0, 0, 0};
  ge::core::Quat turn{0, 0, 0, 1};
};
bool ragdoll_head(const Ragdolls& r, int entity, RagdollHead& out);

// Whether `own` wears a model a body falls as (a figure), not a head.
bool wears_figure(const WorldModels& m, const Placed& own);

// `v_deathcam` (`mode` 0, 1 or 2) on `view` at `t` (s): the classic view as it came, or the eye on
// the head. Ends (and forgets the head) when he lives again or the setting is 0.
void death_view(DeathView& d, int mode, const DeathScene& s, double t, ge::render::FrameView& view);

// Whether his own figure is drawn this frame: dead with the camera on and wearing a figure (his
// body, for its ragdoll), never a head the camera rides.
bool death_view_draws_own(int mode, const DeathScene& s);
inline bool death_view_wants_body(int mode, bool dead) { return mode != 0 && dead; }
// The drawer's last answer for his head, when it has one.
inline const ThingsHead* death_view_drawn(const DeathView& d) {
  return d.drawn.body || d.drawn.piece ? &d.drawn : nullptr;
}

// The view's heading, pitch and roll (engine/camera's conventions) of a forward and an up.
void angles_of_axes(const ge::core::Vec3& forward, const ge::core::Vec3& up, double& heading,
                    double& pitch, double& roll);

}  // namespace shooters_edge::client
