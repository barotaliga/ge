// A MOVEMENT SOMEBODY MADE, for an actor to do again (`rook acts lava.motion`, docs/movies.md § A
// player's own movement): where they were twenty times a second and where they looked, when they
// were in the air and when they fired. `controls film` makes one of a recording of a player's
// controls (motion_controls.hpp); it is text, a line a moment, so anyone changes it:
//
//   ge-motion 1
//   map start                          where it was made; a film on another says where it goes
//   # seconds  x y z  yaw  up          as a film counts them: up is over level, in degrees
//   0      800 720 -40      90  0
//   0.05   800 726.4 -40    90  0
//   0.31   800 790 -40      90  4  air         from here on off the ground, until a line without
//   0.95   800 980 -40      90  0  fires
//   1      200 64 24        0   0  leaps       put there at once: a teleporter
//
// Between two lines they go a smooth way, so a line may be taken out. Times only grow.
//
// `Step` is the same laid down in a film (plan.cpp): in the engine's axes, moved and turned to
// where the film has it, with what the legs do. What they do is worked out from how they go.
//
// ge:summary A player's recorded movement as text an actor in a film performs: read, written, asked
// ge:keywords movie motion ge-motion movement clone mocap performance acts read_motion write_motion
// ge:keywords step_at controls-to-film recorded-movement
// ge:skill movie
// ge:test tests/movie_motion_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/quat.hpp"

namespace ge::movie {

using core::Vec3;

struct Figure;

inline constexpr std::string_view kMotionEnding = ".motion";

struct MotionRow {
  double at_s = 0;
  Vec3 pos{0, 0, 0};       // as the game counts them
  double yaw = 0, up = 0;  // degrees
  bool air = false;        // until the next row
  bool fires = false;
  bool leaps = false;  // was not on the way here from the row before
  std::string note;    // a comment over it
};

struct Motion {
  std::string map;
  std::vector<MotionRow> rows;  // two or more; the first at 0
  double seconds() const { return rows.empty() ? 0 : rows.back().at_s; }
};

// False with `error`: the line, and what may stand there.
bool read_motion(std::string_view text, Motion& out, std::string& error);
// `about`: a comment under the first line.
std::string write_motion(const Motion& motion, std::string_view about);

// One moment of it in a film.
struct Step {
  enum class Legs : uint8_t { stand, walk, run, air };
  double at_s = 0;  // the world's seconds since it began
  Vec3 pos{0, 0, 0};
  double yaw = 0, pitch = 0;  // radians, the engine's; up is positive
  bool air = false, leaps = false;
  double rounds = 0;  // of the walk's or run's clip by now: fewer when they back away
  Legs legs = Legs::stand;
  double since = 0;  // the legs do that from then on
};

// Fills `rounds`, `legs` and `since` by how fast they go and what `figure` (or null) walks at. In
// the air they run on, unless the figure has a clip for it.
void find_legs(std::vector<Step>& steps, const Figure* figure);
// At `t`, between two steps too; before the first and after the last, those.
Step step_at(const std::vector<Step>& steps, double t);

}  // namespace ge::movie
