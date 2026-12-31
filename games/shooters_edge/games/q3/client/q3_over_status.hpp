// ANOTHER GAME'S STATUS BAR OVER QUAKE III ARENA'S RULES: with `cr_items q1` or `q2` its rules wear
// that game's things, and the bar that shows them is that game's own whole (Quake's status bar,
// Quake II's), as Quake III Arena's HUD stands over the others' rules (q3_worn_bar.hpp). The
// player's state is put into the status every classic bar reads (hud/status.hpp):
//
// - **The weapons and the one in hand**: Quake's by its own slots; Quake II's by the numbers its
//   nine have here (`hud::Status::lent`).
// - **The rounds**: these rules keep them a weapon, and Quake counts them a kind: each count is the
//   weapon in hand's when it burns that kind, else the most any weapon carried holds of it.
// - **The armour's class**: the tier of the piece last picked up while any is left. A player first
//   seen wearing some has the least piece that holds as much.
// - **The powers** the bar has a picture of, with their seconds; the others stay in Quake III
//   Arena's own column.
// - **What was picked up**, for Quake II's line and the flash of a new weapon in Quake's bar.
//
// ge:summary Quake's and Quake II's own status bars fed from a Quake III Arena player
// ge:keywords q3 remix cr_items worn-over q3_over_status quake-bar quake2-bar armour-class
// ge:keywords remix-hud
// ge:skill ui shooter classic
// ge:test tests/shooters_edge_q3_worn_bar_test.cpp
#pragma once

#include <string_view>

#include "shooters_edge/games/q3/defs/q3_state.hpp"
#include "shooters_edge/hud/status.hpp"

namespace shooters_edge::server {
struct Q3Wear;
}

namespace shooters_edge::hud {
struct Q3HudInput;
struct Q3HudMemory;
}  // namespace shooters_edge::hud

namespace shooters_edge::client {

// What is remembered of the player from frame to frame.
struct Q3OverMemory {
  hud::Status status;  // the last frame's
  int client = -1;     // whose
  int health = 0, armour = 0, pickup_since = 0;
};

// Whether the bar over `wear`'s things is their game's (Quake's, Quake II's or Return to
// Castle Wolfenstein's).
bool q3_bar_over(const server::Q3Wear* wear);

// `kept.status` for the player `me` at `time` ms, `t` s on the window's clock. `memory` as it has
// seen this frame.
void q3_over_step(Q3OverMemory& kept, const server::Q3Wear& wear,
                  const ge::classic::Q3PlayerState& me, const hud::Q3HudMemory& memory, int time,
                  double t);

// What the other bar shows, taken out of Quake III Arena's own HUD: its status row, its weapon bar,
// its pickup line, and the powers the other has a picture of.
void q3_over_clear(const server::Q3Wear& wear, hud::Q3HudInput& in);

}  // namespace shooters_edge::client
