// BATS AND SPIRITS in Return to Castle Wolfenstein's single player: `func_bats`.
//
// - **A swarm.** Used, it lets `count` bats out about the first corner of the path it names. A
//   leader nobody sees flies the corners in turn, using what each names as it passes; each bat
//   drifts at random within `radius` of it and hurries after it the harder the further behind it
//   is. They go when it is used again, or as it turns toward a corner that leads nowhere.
// - **A spirits' gate** (flag 4), on the last map. Once the script has let the spirits loose and
//   Heinrich fights, it sends one after the player every few seconds, while the player is further
//   than `radius` from the arena's middle, on the gate's side of it, and has been for `delay`
//   seconds. The client flies the spirit: the gate only tells of it.
//
// ge:summary Return to Castle Wolfenstein's bats along a path, and the gates that send spirits
// ge:keywords rtcw func_bats bat swarm path_corner spirit heinrich spawner
// ge:skill shooter
// ge:test tests/rtcw_game_bats_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

inline constexpr int32_t kRtcwTypeBat = 33, kRtcwTypeSpiritGate = 38;
inline constexpr int32_t kRtcwSpEventSpirit = 140;

struct RtcwBat {
  int32_t entity = 0;
  sh::Vec3f off;  // where about the leader it is making for
};

struct RtcwSwarm {
  int32_t entity = 0;
  bool out = false;      // the bats are out
  bool over = false;     // and are to go: it never lets any out again
  bool gate = false;     // a spirits' gate, none of the rest but `due_ms` and `waited`
  bool waited = false;   // the player's `delay` is running or has run
  int32_t due_ms = -1;   // level ms it next acts
  int32_t corner = -1;   // the corner ahead of the leader once it reaches the one it flies to
  sh::Vec3f from, to;    // the leader's leg
  int32_t since_ms = 0;  // when it set out on it
  int32_t takes_ms = 0;  // 0: it stands
  float radius = 0;
  std::vector<RtcwBat> bats;
};
using RtcwSwarms = std::vector<RtcwSwarm>;

// Entity `e.number` set up from its spawn; false when it is no swarm.
bool rtcw_swarm_spawn(RtcwGameRules& r, const RtcwSpEntity& e);
// It is used; false when it is none.
bool rtcw_swarm_use(RtcwGameRules& r, int32_t entity);
void rtcw_swarms_frame(RtcwGameRules& r);

}  // namespace shooters_edge::server
