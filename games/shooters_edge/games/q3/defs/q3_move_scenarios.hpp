// THE RECORDED SCENARIOS OF QUAKE III ARENA'S MOVE: a course of brushes (floor, stairs of every
// height, a gentle and a steep ramp, a pool with a bank, lava, slick, metal and silent floors, a
// low tunnel, a tower to fall from, a pillar, a crate that is an entity) and the scripted runs
// over it: standing, running and stopping, jumps held and re-pressed, strafe jumps at four frame
// times, every stair, the ramps, ducking, wading, swimming and the jump out of water, falls of
// every hardness, the weapon's clock, the holdables, gestures and talk, the dead, spectators,
// noclip, flight and the grapple, jump pads' launches, long and fixed-step commands, a start
// inside a solid, and seeded random walks over all of it.
//
// A recording is text: every `every`th command of a scenario and its last write one line of the
// state's main fields in hex, with a hash folded over EVERY command's whole state and outputs
// since the scenario began, so a difference in any command between two recordings shows in the
// next line. The stepper is a parameter: the move itself (`q3_move`), or anything else that
// claims to be the same move, which is how the move is held to a reference.
//
// ge:summary Quake III Arena's move's recorded scenarios: the course, the scripts, the recording
// ge:keywords q3 q3-move scenarios course recording stepper golden strafe-jump random-walk hash
// ge:keywords stairs ramp pool tunnel tower crate q3_move_recording q3_move_course
// ge:skill classic shooter testing
// ge:test tests/classic_q3_move_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/trace.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"

namespace ge::classic {

// The entity number the course's crate answers a trace with.
inline constexpr int32_t kQ3CourseCrate = 77;

// The course, read back as a map and ready to trace.
struct Q3MoveCourse {
  ge::bsp::Map map;
  std::unique_ptr<ge::bsp::BrushTracer> tracer;
  // The world a move runs through: the brushes, with the crate's hits named as an entity's.
  Q3World world();
};
std::unique_ptr<Q3MoveCourse> q3_move_course(std::string* error);

// What steps a state by a command: `q3_move` by default. `begin`, when set, is told each
// scenario's name as it starts (a watcher that wants to know whose commands it is stepping).
// `jump_pad` is what a jump pad's touch does to a state: `q3_touch_jump_pad` by default.
struct Q3MoveStepper {
  void* ctx = nullptr;
  void (*step)(void* ctx, Q3PlayerState& ps, Q3Move& m, const Q3World& world) = nullptr;
  void (*begin)(void* ctx, const char* scenario) = nullptr;
  void (*jump_pad)(void* ctx, Q3PlayerState& ps, int32_t pad, Vec3f launch) = nullptr;
};

// A player state as a spawn leaves it: 100 health, the gauntlet and the machinegun with 100
// rounds, standing speed and gravity, in the air at `origin` at time 1000.
Q3PlayerState q3_spawn_state(Vec3f origin);

// Every scenario run through `stepper` (null `step`: the move itself), as lines.
std::vector<std::string> q3_move_recording(const Q3World& world, Q3MoveStepper stepper = {},
                                           int every = 8);

// An endless flat floor at z 0 with nothing on it, for a run that needs room.
Q3World q3_flat_world();

// One strafe-jumping run from (0, 0) for a chart: the horizontal speed after each of `commands`
// commands of `msec`: 400 ms of run up, then forward and a side held, a jump on every landing
// with the side changed, the view turned to the best angle for the wish.
std::vector<float> q3_strafe_jump_speeds(const Q3World& world, int commands, int msec);

}  // namespace ge::classic
