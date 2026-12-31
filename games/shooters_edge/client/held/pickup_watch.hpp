// THE THING JUST PICKED UP, found from the picture: rules that tell their client nothing of a
// pickup but words (Quake's) wear a game whose HUD shows the thing's icon and name (`cr_items`).
// The things drawn within a player's reach are kept from frame to frame, and the one no longer
// there, or there only as a hologram coming back, is what he took.
//
//   watch_pickups(watch, fx.models, models, feet, t);       // each frame, after step_fx
//   status.picked_model = watch.model, status.picked_at_s = watch.at_s;
//
// A body, a gib or a missile that goes beside him is found as well: whoever reads the model's name
// knows which are items.
//
// ge:summary The item a player just took, found as the thing gone from within his reach
// ge:keywords pickup watch_pickups picked_model picked_at_s remix worn-bar reach vanished-item
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_worn_bar_test.cpp
#pragma once

#include <span>
#include <string>
#include <vector>

#include "shooter/vec.hpp"
#include "shooters_edge/client/world/world_models.hpp"

namespace shooters_edge::client {

struct PickupWatch {
  struct Near {
    int entity = 0, modelindex = 0;
  };
  std::vector<Near> near, now;  // within reach last frame, and this one's as they are found
  ge::shooter::Vec3f feet{};    // where he stood then
  double t = -1;                // s: when that was
  std::string model;            // the last thing taken ("" none yet)
  double at_s = 0;              // and when, s; 0 never
};

// `models` as drawn at `t` s, named by `names`, round a player standing at `feet` (his origin).
void watch_pickups(PickupWatch& w, std::span<const Placed> models,
                   std::span<const std::string> names, const ge::shooter::Vec3f& feet, double t);

}  // namespace shooters_edge::client
