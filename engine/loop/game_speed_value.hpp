// GAME SPEED'S VALUES alone: the struct `timescale` and `fixedtime` bind to and their limits,
// without the clock or the console, for a header that only carries the setting (a server's
// config). What they do: loop/game_speed.hpp.
//
// ge:summary Game speed's values: the GameSpeed struct and its limits, nothing else
// ge:keywords game-speed timescale fixedtime game-speed-value
// ge:skill sim
// ge:test tests/loop_game_speed_test.cpp
#pragma once

#include <cstdint>

namespace ge::loop {

inline constexpr double kMinTimescale = 0.01, kMaxTimescale = 100;
inline constexpr int32_t kMaxFixedMs = 1000;

struct GameSpeed {
  double timescale = 1;  // `timescale`: game time per second of the wall's
  int32_t fixed_ms = 0;  // `fixedtime`: game time a frame, ms (0: off)
};

}  // namespace ge::loop
