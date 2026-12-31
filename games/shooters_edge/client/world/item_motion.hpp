// HOW AN ITEM LYING ABOUT MOVES, by the game it is of: the one answer for the game itself and for
// every game that borrows it (`cr_items`). Quake's and Quake II's turn a hundred degrees a second
// or lie still, and Quake II's light pulses; none of them bobs. Quake III Arena's have a clock of
// their own (`q3_item_clock`), drawn by its own drawer under any rules.
//
//   const ItemMotion m = item_motion("models/weapons/g_rail/tris.md2", model.flags);
//   yaw = m.turns() ? item_turn(t) : placed_yaw;
//   light += item_pulse(t);  // m.glows
//
// ge:summary Whether an item turns or glows by its own game, and its turn and pulse at a time
// ge:keywords item-motion item_motion item_turn item_pulse spin glow cr_items remix one-path
// ge:skill classic render
// ge:test tests/shooters_edge_home_borrowed_arms_test.cpp
#pragma once

#include <cmath>
#include <cstdint>
#include <string_view>

#include "core/libm/libm.hpp"

namespace shooters_edge::client {

struct ItemMotion {
  bool file_turns = false;  // its model file says so (Quake's way)
  bool rules_turn = false;  // its game's items list does (Quake II's way)
  bool glows = false;       // its light pulses
  bool turns() const { return file_turns || rules_turn; }
};
// The model `name`, its file's flags `flags`.
ItemMotion item_motion(std::string_view name, uint32_t flags);

// Degrees about the upright at `t` seconds.
inline float item_turn(double t) { return static_cast<float>(std::fmod(t * 100, 360.0)); }
// What a glowing one's light gains at `t` seconds, of full light.
inline constexpr float kItemPulse = 0.1f;
inline float item_pulse(double t) { return static_cast<float>(0.1 * ge::core::libm::sin(7 * t)); }

}  // namespace shooters_edge::client
