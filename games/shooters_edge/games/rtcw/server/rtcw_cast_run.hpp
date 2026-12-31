// A SINGLE PLAYER CHARACTER'S STRAIGHT RUN: before a chasing character asks its bot map for a way,
// it tries running straight at what it chases, and takes that run when a trial of it gets there.
//
// - **When it tries** (`rtcw_cast_run_tries`): only on the ground, and only when a slow runner
//   (running speed under 120) or when a line from it to what it chases reaches that or nothing.
// - **The trial** (`rtcw_cast_run_trial`): a copy of its body runs the player move ten times for
//   0.8 seconds each, every time heading flat (in water: straight) at the goal at the bot library's
//   full 400, the command made as its hands would make it, without footsteps. It gets there when
//   it touches what it chases, or, for a marker, when it passes the marker within 8 of the line it
//   ran. It is stopped when it touches anything else that is not the ground under it: a client,
//   an entity that is not a mover at rest, or a scripted mover.
// - **Taken** (`rtcw_cast_run_taken`): a trial that got there is taken unless it slid along an
//   obstacle: the runs it took (0.8 s each, the one it got there on not counted) must stay under a
//   second plus the time the distance takes at its running speed. Then it runs at the goal at 400
//   and looks along the run.
//
// ge:summary Return to Castle Wolfenstein's character straight run: a trial of the player move
// ge:keywords rtcw cast straight-run predict-movement chase simulate-movement
// ge:skill shooter
// ge:test tests/rtcw_cast_run_test.cpp
#pragma once

#include <cstdint>

#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace shooters_edge::server {

// What the trial asks of the game.
struct RtcwRunHost {
  void* ctx = nullptr;
  ge::classic::RtcwWorld world{};
  // Whether touching `entity` (not the world, not the goal, not the ground) stops the trial.
  bool (*stops)(void* ctx, int32_t entity) = nullptr;
  // The command the character's hands make to move along `dir` at the bot library's `speed`.
  ge::classic::RtcwCommand (*command)(void* ctx, ge::shooter::Vec3f dir, float speed) = nullptr;
  int32_t depth = 0;  // how deep in water it stands: from 1 its way is not held flat
};

struct RtcwRunGoal {
  int32_t entity = -1;
  ge::shooter::Vec3f at;
  bool marker = false;
};

enum class RtcwRunStop : uint8_t { kNone, kReached, kStopped };
struct RtcwRunTrial {
  RtcwRunStop stop = RtcwRunStop::kNone;
  int32_t runs = 0;  // the runs before the one it stopped on
  ge::shooter::Vec3f end;
};

// Whether it tries: on the ground, and a slow runner or a clear line (`clear`) to the goal.
bool rtcw_cast_run_tries(bool on_ground, float running_speed, bool clear);
// The way from `from` to `to`: flat unless swimming, of length 1 (0 when there); the distance.
float rtcw_cast_run_way(ge::shooter::Vec3f from, ge::shooter::Vec3f to, bool swimming,
                        ge::shooter::Vec3f& dir);
// The trial run from `ps` (copied).
RtcwRunTrial rtcw_cast_run_trial(ge::classic::RtcwPlayerState ps, const RtcwRunGoal& goal,
                                 bool swimming, const RtcwRunHost& host);
// Whether a trial is taken, with `distance` to the goal and the body's speed and run scale.
bool rtcw_cast_run_taken(const RtcwRunTrial& trial, float distance, float speed, float run_scale);

// The bot library's full speed, which the run moves at, and the running speed under which a
// character tries the run without looking for a clear line first.
inline constexpr float kRtcwRunSpeed = 400, kRtcwRunSlowRunner = 120;

}  // namespace shooters_edge::server
