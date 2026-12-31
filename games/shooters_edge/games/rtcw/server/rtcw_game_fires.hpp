// WHOM FIRE AND A TESLA'S BOLTS MEET in single player. The fire of rtcw_fire.hpp flies here too,
// twenty times a second, out of every flamethrower that fires, every fire trap that is lit and
// every burning zombie's mouth, and each flame near a body with nothing between adds to its heat
// (rtcw_peril_met), at most every 100 ms. A held tesla looks for foes five times a second and
// strikes the four nearest: of another side, ahead, in reach and in sight.
//
// - The player's own fire burns the player only where it all but touches the middle.
// - The one kind that carries a venom gun is never heated.
// - Nothing leaves a nozzle under water.
//
// `rtcw_fires_frame` runs once a frame after everyone has fired, before the perils' own frame.
//
// ge:summary Single player's flamethrowers, fire traps and teslas: whom they reach each frame
// ge:keywords rtcw rtcw_fires flamethrower tesla lightning fire-trap flame harm nozzle foe reach
// ge:skill shooter
// ge:test tests/rtcw_game_fires_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "shooters_edge/games/rtcw/defs/rtcw_fire.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

// A tesla held on its foes, in single player: how often it strikes, and how far.
inline constexpr int32_t kRtcwTeslaEveryMs = 200;
inline constexpr float kRtcwTeslaReach = 800;

struct RtcwFires {
  gc::RtcwFire fire;                                  // its laws are single player's
  std::array<int32_t, kRtcwGameClients> heated_ms{};  // when a flame last met each body
  std::array<int32_t, kRtcwGameClients> looked_ms{};  // when each tesla last looked for foes
  std::vector<gc::RtcwNozzle> nozzles;                // of this frame
};

void rtcw_fires_frame(RtcwGameRules& r);

}  // namespace shooters_edge::server
