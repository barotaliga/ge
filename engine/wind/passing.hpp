// THE AIR A PASSING BODY MOVES: what a runner, a rocket or a thrown thing does to the air it goes
// through, read at a point near its path (a torch's flame, smoke, a curtain). Two parts, both off
// the body's own size, drag and speed:
//
// - THE SHOVE as it goes by: the air parting round it, the flow round a moving ball, or round a
//   post for a tall body. It falls with the cube of the distance (the square near a tall one),
//   points away from a body coming on, back along its side as it passes, and is gone with it.
// - THE WAKE it drags after it. The drag's push stays in the air: a bell of moving air as wide as
//   the body, slowing as it spreads by taking in the still air round it at a quarter of its own
//   speed. So it is strong and narrow behind a fast body and a slow wide drift seconds later, its
//   speed falling as the two thirds power of time for a small body (the far wake of any shape). It
//   is rough: eddies as wide as the wake turn over as fast as it moves, on the body's own seed.
//
// So a flame bends by the mass of air a thing moves and by how near and how fast it goes: a runner
// at arm's length throws a torch's flame over and leaves it wavering, a rocket does so only from a
// hand away, and a walker across the hall does nothing.
//
// One `PassingAir` a scene: `pass_body` each body every frame at its place and velocity, `settle`
// once, then `passing_at` as often as asked. A body not passed again leaves its wake behind to die.
// A jump (a teleporter, a new life) starts a new path. A blast's wind is `Source::blast`
// (sources.hpp).
//
// ge:summary The air a passing body moves: its shove going by and the wake it leaves, at a point
// ge:keywords wind wake passing-body slipstream drag shove draught runner rocket-wake flame-bend
// ge:keywords pass_body passing_at entrainment turbulence player-wind
// ge:skill water
// ge:test tests/wind_passing_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "wind/field.hpp"

namespace ge::wind {

struct Body {
  double radius = 0.3;       // m: half its width across its way
  double half_height = 0.6;  // m: a tall body's middle to where its round end begins; 0: a ball
  double drag_m2 = 0.65;     // its drag area (drag coefficient times the area it shows). Below 0 it
};  // blows the air back the way it came: a rocket's motor

inline constexpr Body kRunner{0.3, 0.6, 0.65};  // a person running upright, in gear
// A ball of radius `r`.
constexpr Body ball_body(double r) { return {r, 0, 0.47 * 3.14159265 * r * r}; }

inline constexpr int kPassingSteps = 40;       // places kept of one body's path
inline constexpr double kPassingLife = 4;      // s: a wake older than this is still air
inline constexpr double kPassingLeast = 0.03;  // m/s: less than this is no wind at all

struct PassingPath {
  struct Step {
    double at[3] = {0, 0, 0};
    double v[3] = {0, 0, 0};
    double t = 0;
  };
  uint32_t id = 0;
  Body body;
  std::array<Step, kPassingSteps> steps{};  // a ring; `head` the newest
  int head = 0, count = 0;
  bool over = false;                            // its body jumped away: only the wake is left
  double lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};  // where its air can be felt (`settle`)
};

struct PassingAir {
  std::vector<PassingPath> paths;
};

// The body `id` is at `at` (its middle) moving at `v`, m/s, at the moment `t`.
void pass_body(PassingAir& air, uint32_t id, const Body& body, const double at[3],
               const double v[3], double t);
// Once a frame after the frame's bodies: old wakes are dropped and each path's reach is worked out.
void settle(PassingAir& air, double t);
// The air they move at (x, y, z) at `t`: 0 far from every path.
Air passing_at(const PassingAir& air, double x, double y, double z, double t);

// A wake's half width (m) and its speed on its axis as a share of the body's, `way` m behind it.
struct Wake {
  double width = 0;
  double share = 0;
};
Wake wake_behind(const Body& body, double way);

}  // namespace ge::wind
