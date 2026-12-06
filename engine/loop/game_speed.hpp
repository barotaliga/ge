// GAME SPEED: how much game time a frame of the wall clock is worth, for every game on the engine.
// Two settings, both cheats (a server's `sv_cheats` 1, or a game played alone), each read every
// frame:
// - `timescale` (a number, 1 the default): game time runs this many times as fast as the wall
//   clock. 0.25 slows a fight to a quarter for a film or a look at a bug; 4 skips through a match.
// - `fixedtime` (milliseconds, 0 the default: off): every frame advances exactly this much game
//   time, however long it took. A run then depends only on how many frames it had, not on the
//   machine's speed: a test, a capture at a set frame rate, a recording replayed frame by frame.
//   It wins over `timescale` while set.
//
// The host keeps its frame clock (engine/loop/run_clock.hpp) and hands it `game_seconds`, not the
// wall clock's: a stall is clamped BEFORE the scale (a hitch at timescale 4 is still at most
// kMaxFrameSeconds of the wall's, four times that of the game's), so a fast timescale is never
// cut back to the clamp. A dedicated server, whose frames are fixed, waits `wall_seconds` between
// them instead (engine/server/main.cpp, for a game whose `ServerGame::game_speed` is set): at
// timescale 2 it runs its frames twice as often.
//
//   GameSpeed speed;  add_game_speed_cvars(cvars, speed);   // once, the game's cvars
//   each frame:  const int steps = frame(clock, game_seconds(speed, clock, elapsed_s));
//
// A game's own spelling of either (another unit, another name) is a synonym in its layer
// (console/cvar.hpp's `add_scaled_synonym`: seconds a frame is `fixedtime` times 0.001).
//
// ge:summary Game speed: timescale and fixedtime, the game time a frame of the wall clock is worth
// ge:keywords game-speed timescale fixedtime slow-motion fast-forward fixed-frame-time cheat
// ge:keywords game_seconds wall_seconds add_game_speed_cvars frame-time time-scale
// ge:skill sim console
// ge:test tests/loop_game_speed_test.cpp
#pragma once

#include <cstdint>

#include "console/cvar.hpp"
#include "core/num.hpp"
#include "loop/run_clock.hpp"

namespace ge::loop {

inline constexpr double kMinTimescale = 0.01, kMaxTimescale = 100;
inline constexpr int32_t kMaxFixedMs = 1000;

struct GameSpeed {
  double timescale = 1;  // `timescale`: game time per second of the wall's
  int32_t fixed_ms = 0;  // `fixedtime`: game time a frame, ms (0: off)
};

// The scale in force: `timescale` held to its range (a NaN or an unset 0 reads as 1).
inline double scale(const GameSpeed& g) {
  const double t = g.timescale;
  if (!(t > 0)) return 1;
  return core::num::min(core::num::max(t, kMinTimescale), kMaxTimescale);
}

// The game time a frame that took `elapsed_s` of the wall clock is worth: `fixedtime` when set,
// else the wall's time clamped to the clock's `max_frame` and then scaled.
inline double game_seconds(const GameSpeed& g, double max_frame_s, double elapsed_s) {
  if (g.fixed_ms > 0) return static_cast<double>(g.fixed_ms) / 1000;
  const double taken = core::num::min(core::num::max(0.0, elapsed_s), max_frame_s);
  return taken * scale(g);
}

// The wall time between two fixed frames of `step_s` of game time (a dedicated server's wait):
// the step over the scale. `fixedtime` changes nothing here: the frames are fixed already.
inline double wall_seconds(const GameSpeed& g, double step_s) { return step_s / scale(g); }

// A run clock's frame at the game's speed: `elapsed_s` of the wall clock in, the steps to take
// out. The clamp has been applied by `game_seconds`, so the clock is handed the scaled time with
// no second clamp.
inline int frame(RunClock& c, const GameSpeed& g, double elapsed_s) {
  if (c.paused) return 0;
  const double game = game_seconds(g, c.max_frame, elapsed_s);
  const double wall = core::num::max(0.0, elapsed_s);
  c.dropped += wall - core::num::min(wall, c.max_frame);
  return take(c, game);
}

// The two settings bound to `g`, cheats, with `extra` flags beside (a server's kServer). Both are
// read every frame, so a change takes effect at the next one.
inline void add_game_speed_cvars(console::Cvars& cvars, GameSpeed& g, uint32_t extra = 0) {
  namespace cn = console;
  cvars.bind({.name = "timescale",
              .fallback = "1",
              .flags = cn::kCheat | extra,
              .help = "How fast game time runs against the clock on the wall.",
              .kind = cn::CvarKind::number,
              .min = kMinTimescale,
              .max = kMaxTimescale,
              .values = "1: real time (the default); 0.25: a quarter speed; 4: four times as fast",
              .related = "fixedtime"},
             &g.timescale);
  cvars.bind({.name = "fixedtime",
              .fallback = "0",
              .flags = cn::kCheat | extra,
              .help = "Game time every frame advances by, in milliseconds, however long it took.",
              .kind = cn::CvarKind::integer,
              .min = 0,
              .max = kMaxFixedMs,
              .values = "0: off, game time follows the clock (the default); N: N milliseconds a "
                        "frame",
              .related = "timescale"},
             &g.fixed_ms);
}

}  // namespace ge::loop
