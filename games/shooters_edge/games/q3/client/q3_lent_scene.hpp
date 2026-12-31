// QUAKE III ARENA'S THINGS LENT TO ANOTHER GAME'S RULES (`cr_items q3`), as its own scene.
//
// Another game's rules know its items, missiles and weapons only as models in their list. Drawn as
// plain models they would hang still: how a thing of Quake III Arena's looks and moves (the bob
// and the turn, a health's sphere, a power-up's ring, a weapon half as large again, a missile's
// spin, the hands, the barrel and the flash) is its drawer's, not its model's. So each frame's
// placed models are sorted back into the scene that drawer reads (q3_scene.hpp), and it draws them
// as it draws its own:
//
//     Q3LentTable table = q3_lent_table(names);          // once, with the world's read
//     q3_lent_scene(state, table, fx, time_ms, eye, scene);   // every frame
//
// - **An item**: a placed model that is some item's first model. One that was gone and shows again
//   came back for taking (`back_ms`), where the frame lists the whole level (`FxFrame::whole`).
// - **A missile**: a model a weapon of its throws; the way it left is its first move, and one that
//   has not moved for a tenth of a second is at rest.
// - **The hand**: `FxFrame::lent_hand` (client/held/lent_hand.hpp) as the viewer's own figure, with
// the
//   stride's counter and the landings worked out from how the player moves.
//
// ge:summary Quake III's items, missiles and held weapon under other games' rules, as its own scene
// ge:keywords q3 lent-things q3_lent_scene q3_lent_table cr_items remix item-spin item-bob sphere
// ge:keywords held-weapon barrel-spin missile hands-frame q3_lent_hands
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_lent_test.cpp
#pragma once

#include <cmath>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

#include "shooter/vec.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/games/q3/client/q3_effects.hpp"
#include "shooters_edge/games/q3/client/q3_lent_names.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"

namespace shooters_edge::client {

// This game's eye over a standing player's place, units: what leaves the weapon (its brass) is
// placed from there, so it keeps its place in the view under rules whose eye stands lower.
constexpr float kQ3LentEye = 26;

struct Q3LentState {
  struct Seen {
    int32_t model = 0, seen_ms = 0;
    int32_t back_ms = -1;  // when it showed again
    ge::shooter::Vec3f at{}, launch{}, velocity{};
    int32_t moved_ms = 0;
  };
  std::unordered_map<int32_t, Seen> seen;  // by entity
  int32_t now_ms = -1;
  float stride = 0;  // the stride's counter
  bool grounded = true;
  float fall = 0;  // units a second, down, as last seen in the air
  int32_t landed_ms = 0;
  float land_dip = 0;
  std::vector<Q3LiveEffect> live;  // what its shots left, while it lasts
};

// `fx`'s models and hand as a scene at `time_ms`; the hand's figure stands at `feet`, looking
// along `view` (pitch, yaw, roll). The items coming back as holograms are not in it: `holograms`
// gets their places in `fx.models`.
void q3_lent_scene(Q3LentState& state, const Q3LentTable& table, const FxFrame& fx, int32_t time_ms,
                   const ge::shooter::Vec3f& feet, const ge::shooter::Vec3f& view, Q3Scene& scene,
                   std::vector<size_t>& holograms);

// The frames of the hands' model a lent weapon hangs on: its shot's run, or the run it is put away
// and taken out on. `share` is how much of `frame` shows over `before`.
struct Q3LentHands {
  int before = 0, frame = 0;
  float share = 1;
};
Q3LentHands q3_lent_hands(const LentHand& hand);

// The field of view across that drop reads for a weapon lent to an older game, degrees: those games
// keep the view's height and widen it on a wide screen, so what the player asked for is the width a
// 4:3 screen of that height has (`fov_y`, degrees), never the widened one.
inline float q3_lent_fov(float fov_y) {
  constexpr float kHalf = 3.14159265f / 360.0f;
  return std::atan(std::tan(fov_y * kHalf) * 4.0f / 3.0f) / kHalf;
}

}  // namespace shooters_edge::client
