// MOVING PARTS THAT ANSWER A SHOT in Return to Castle Wolfenstein's single player: the ones a map
// gives a `health`.
//
// - A **button, door or still brush** at rest is used by whoever hit it, however lightly.
// - A **scripted mover** loses the health: its script hears `pain <health now> <before>`, and at
//   none `death`, after which the mover is gone. One marked so gives way only to a grenade's or a
//   rocket's blow.
//
// ge:summary Return to Castle Wolfenstein's shootable buttons, doors and scripted movers
// ge:keywords rtcw func_button func_door func_static script_mover health shootable pain death
// ge:skill shooter
// ge:test tests/rtcw_game_targets_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

struct RtcwTarget {
  int32_t entity = 0;
  int32_t health = 0;     // a scripted mover's; 0 of one that is only used
  bool scripted = false;  // else a hit uses it
  bool blasts_only = false;
};
using RtcwTargets = std::vector<RtcwTarget>;

// `e` listed when the map lets it be hurt.
void rtcw_target_spawn(RtcwGameRules& r, const RtcwSpEntity& e);
// Whether a hit on `entity` does anything.
bool rtcw_is_target(const RtcwGameRules& r, int32_t entity);
// A hit on it by `attacker`, already eased: false when it is no target.
bool rtcw_target_harm(RtcwGameRules& r, int32_t entity, int32_t attacker, int32_t damage,
                      int32_t cause);

}  // namespace shooters_edge::server
