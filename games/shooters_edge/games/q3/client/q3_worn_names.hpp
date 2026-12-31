// WHAT QUAKE III ARENA'S HUD CALLS ANOTHER GAME'S THINGS while the rules wear them (classic remix's
// `cr_items`, `sv_wear`): the weapon bar's icons and the name under it, the line and picture of a
// pickup, and the picture beside the rounds left are the other game's own
// (profiles/thing_labels.hpp), or have the names of ours. A place that game puts nothing in keeps
// Quake III Arena's.
//
//   hud::q3_hud_names(in);
//   hud::q3_hud_fill(memory, ps, time, in);
//   q3_worn_names(view->scene.wear, memory.pickup_item, art, kept, in);  // `kept` outlives `in`
//
// ge:summary Another game's names and icons in Quake III Arena's weapon bar and pickup line
// ge:keywords q3 q3_worn_names cr_items sv_wear weapon-icon pickup-icon pickup-words remix-names
// ge:skill ui classic
// ge:test tests/shooters_edge_thing_labels_test.cpp
#pragma once

#include <array>
#include <string>

#include "shooters_edge/games/q3/client/q3_hud_draw.hpp"
#include "shooters_edge/games/q3/hud/q3_hud.hpp"

namespace shooters_edge::server {
struct Q3Wear;
}

namespace shooters_edge::client {

// The names made for what is worn, which the HUD's input points into.
struct Q3WornNames {
  const server::Q3Wear* wear = nullptr;  // whose they are
  std::array<std::string, hud::kQ3HudSlots> weapon, icon;
  std::string pickup, pickup_icon;
};

// `in`'s names and pictures under `wear` (null: left as they are); a picture `art` cannot read
// leaves Quake III Arena's. `pickup_item`: the last pickup's row of the item table (0 none).
void q3_worn_names(const server::Q3Wear* wear, int pickup_item, Q3HudArt& art, Q3WornNames& kept,
                   hud::Q3HudInput& in);

}  // namespace shooters_edge::client
