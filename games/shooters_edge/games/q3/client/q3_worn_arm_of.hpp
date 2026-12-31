// Which weapon a row Quake III Arena wears is, as its own game's hand knows it
// (client/held/worn_hand.hpp).
//
// ge:summary A worn weapon row as the arm its own game's hand steps
// ge:keywords q3 q3_worn_arm_of worn-hand view-model remix cr_items weapon-row
// ge:skill classic shooter
// ge:test tests/shooters_edge_home_borrowed_arms_test.cpp
#pragma once

#include <string_view>

#include "shooters_edge/client/held/worn_hand.hpp"
#include "shooters_edge/profiles/arsenal.hpp"

namespace shooters_edge::client {

// `row` of game `game`'s arsenal.
inline WornArm q3_worn_arm_of(std::string_view game, const profiles::WeaponRow& row) {
  using profiles::Fire;
  constexpr float kNonStop = 0.25f;  // s between shots
  if (profiles::fire_is_q2(row.fire))
    return {.game = "q2",
            .id = static_cast<int>(row.fire) - static_cast<int>(profiles::kFireQ2First)};
  return {.game = game,
          .id = row.slot - 1,
          .runs_on = row.fire == Fire::spike || row.fire == Fire::beam || row.fire == Fire::flame ||
                     (row.fire == Fire::pellets && row.refire < kNonStop)};
}

}  // namespace shooters_edge::client
