// THE RECORDED SCENARIOS OF RETURN TO CASTLE WOLFENSTEIN'S MOVE: a course of brushes (a floor,
// stairs of five rises, a gentle and a steep ramp, a pool of water, one of slime and one of lava,
// a ladder, slick, metal, wooden and silent floors, a low tunnel, a tower to fall from, a pillar
// to lean round, a crate that is an entity) and scripted runs over it: standing, walking,
// running, sprinting until the stamina runs out and resting it back, jumps held and pressed
// again, jumps backwards, strafe jumps at four frame times, every stair, the ramps, crouching and
// the tunnel, wading, swimming and the jump out of water, the slime, falls of every height, the
// ladder up, down and off, leaning in the open and at the pillar, the weapons' clocks (a pistol,
// a machine gun held down, a reload, a switch, a grenade's fuse, the rotary gun's spin), the
// cast's characters, the dead, spectators, noclip, frozen and held players, long and fixed-step
// commands, and seeded random walks over all of it.
//
// A recording is text: every `every`th command of a scenario and its last write one line of the
// state's main fields in hex, with a hash folded over EVERY command's whole state, keep and
// outputs since the scenario began, so a difference in any command shows in the next line. The
// stepper is a parameter, which is how the move is held to a reference: anything that claims to be
// the same move steps the same scripts. The dice are the scenario's own, seeded by its name.
//
// The course is traced as each release's server traces a player: the capsule in single player,
// the box in multiplayer.
//
// ge:summary Return to Castle Wolfenstein's move's recorded scenarios: the course, the scripts
// ge:keywords rtcw rtcw-move scenarios course recording stepper golden sprint lean ladder slime
// ge:keywords strafe-jump random-walk rtcw_move_recording rtcw_move_course
// ge:skill classic shooter testing
// ge:test tests/rtcw_move_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/trace.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace ge::classic {

// The entity number the course's crate answers a trace with.
inline constexpr int32_t kRtcwCourseCrate = 77;

// The course, read back as a map and ready to trace.
struct RtcwMoveCourse {
  ge::bsp::Map map;
  std::unique_ptr<ge::bsp::BrushTracer> tracer;
  // What a release's world traces with: the capsule or the box.
  struct Side {
    ge::bsp::BrushTracer* tracer = nullptr;
    bool capsule = false;
  };
  Side sides[2];
  // The world a player moves through on `release`'s server: the brushes, the crate's hits named
  // as an entity's.
  RtcwWorld world(RtcwRelease release);
};
std::unique_ptr<RtcwMoveCourse> rtcw_move_course(std::string* error);

// What steps a state by a command. `begin`, when set, is told each scenario's name as it starts.
struct RtcwMoveStepper {
  void* ctx = nullptr;
  void (*step)(void* ctx, RtcwPlayerState& ps, RtcwMoveKeep& keep, RtcwMove& m,
               const RtcwWorld& world, const RtcwMoveRules& rules) = nullptr;
  void (*begin)(void* ctx, const char* scenario) = nullptr;
};

// A player state as the game's spawn leaves it: 100 health, the knife, the pistol and the machine
// gun loaded, the speeds, scales and boxes of a spawned player, rested, in the air at `origin`
// at time 1000.
RtcwPlayerState rtcw_spawn_state(Vec3f origin);

// The rules each release's recording runs under.
RtcwMoveRules rtcw_move_rules(RtcwRelease release);

// Every scenario of `release` run through `stepper` (`step` must be set), as lines.
std::vector<std::string> rtcw_move_recording(const RtcwWorld& world, RtcwRelease release,
                                             RtcwMoveStepper stepper, int every = 8);

}  // namespace ge::classic
