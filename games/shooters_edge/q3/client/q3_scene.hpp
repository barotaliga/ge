// WHAT MOVES IN A QUAKE III ARENA FRAME, SORTED FOR WHOEVER DRAWS IT: the figures, the items lying
// about, the shots in flight and the lights things carry, each already at its place on its path at
// the frame's time. A drawer reads this and the packs; it reads no wire state.
//
// The scene rides the frame's own view (`Q3DemoView::scene`, q3_demo_play.hpp), so a recording and
// a joined match hand the same thing over. It is made by `q3_scene_add`, once an entity of the
// snapshot, and `q3_scene_own` for the player whose eyes the frame is seen through (the snapshot
// lists everyone but that player).
//
//   figures    a player or a corpse: `pose` is ready for the figure's animation
//              (games/shooters_edge/q3/defs/q3_figure.hpp; the drawer fills `frame_ms` and keeps a
//              `Q3FigureMemory` an `entity`), `client` picks the look off the frame's names
//              (`DemoState::figures`, `skins`), `own` marks the viewer's (drawn in a mirror or
//              from outside, never from its own eyes)
//   items      `item` is the item table's row (games/shooters_edge/q3/defs/q3_items.hpp); one
//   picked up
//              and waiting to come back is hidden, so it is not here
//              `origin` and `angles` are where it rests: every item listed turns and bobs,
//              which is the drawer's to add off the frame's clock
//   shots      a missile or a hook by the `weapon` that threw it, with where it heads
//   lights     a colour 0..1 and a reach in units, at whatever carries it. Every light is given
//              anew each frame as it is in that frame, a short flash with its reach already
//              faded, so a drawer keeps no clock for one
//
// An entity marked not to be drawn is in none of the lists. A light is listed for whatever
// carries one, a door or a lift among them.
//
// ge:summary Quake III Arena's frame sorted into figures, items, shots and lights for a drawer
// ge:keywords q3 scene q3_scene_add q3_scene_own figure item missile light pose drawer seam
// ge:skill shooter render
// ge:test tests/shooters_edge_q3_scene_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "shooter/vec.hpp"
#include "shooters_edge/q3/defs/q3_figure.hpp"
#include "shooters_edge/q3/defs/q3_state.hpp"

namespace shooters_edge::client {

struct Q3SceneFigure {
  int32_t entity = 0;  // the entity's number: the key a drawer remembers a figure by
  int32_t client = 0;  // whose look it wears
  ge::shooter::Vec3f origin{};
  ge::classic::Q3FigureInput pose{};  // all but `frame_ms`
  int32_t weapon = 0;                 // held in the hands; 0 none
  int32_t powers = 0;                 // a bit a power carried (the quad's glow, a flag on the back)
  bool firing = false;
  bool own = false;
};

struct Q3SceneItem {
  int32_t entity = 0;
  int32_t item = 0;  // the item table's row
  ge::shooter::Vec3f origin{};
  ge::shooter::Vec3f angles{};
};

struct Q3SceneShot {
  int32_t entity = 0;
  int32_t weapon = 0;
  bool hook = false;  // a grapple's hook, with its line back to `owner`
  int32_t owner = -1;
  ge::shooter::Vec3f origin{};
  ge::shooter::Vec3f angles{};
  ge::shooter::Vec3f velocity{};  // units a second
};

struct Q3SceneLight {
  int32_t entity = 0;
  ge::shooter::Vec3f origin{};
  std::array<float, 3> colour{};  // 0..1
  float reach = 0;                // units
};

struct Q3Scene {
  int32_t time_ms = 0;
  std::vector<Q3SceneFigure> figures;
  std::vector<Q3SceneItem> items;
  std::vector<Q3SceneShot> shots;
  std::vector<Q3SceneLight> lights;
};

// `e` of a snapshot at `scene.time_ms` put in the list its kind belongs to (none: a mover, a
// trigger, an event, anything hidden). Movers stay the shared state's (`DemoState::entities`).
void q3_scene_add(Q3Scene& scene, const ge::classic::Q3EntityState& e);
// The viewer's own figure, off the player state (nothing while watching without a body).
void q3_scene_own(Q3Scene& scene, const ge::classic::Q3PlayerState& own);

}  // namespace shooters_edge::client
