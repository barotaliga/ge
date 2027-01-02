// WAYS LAID DOWN for the timeline (plan.cpp): a walk's corners cut and set on the ground, a jump
// thrown, and somebody's recorded movement (motion.hpp) performed in the film: where it was made,
// or moved and turned to begin somewhere else, its steps on the ground that is there.
//
// ge:summary A film's moves laid: corners cut, jumps thrown, a recorded movement put where it goes
// ge:keywords movie acting lay_way throw_move lay_motion acts placed turned footing performance
// ge:skill movie
// ge:test tests/movie_motion_test.cpp
#pragma once

#include <string>
#include <vector>

#include "movie/motion.hpp"
#include "movie/plan.hpp"

namespace ge::movie {

// Corners cut, evenly spaced, each point on the ground (`feet`), the height eased over the stairs.
void lay_way(const Stage& stage, const std::vector<Vec3>& corners, bool feet,
             std::vector<Vec3>& way, std::vector<double>& at);

// A jump of two points: how high decides how long, or how long how high.
void throw_move(const Stage& stage, Move& m, const Direction& d);

// Where a movement begins. Not `moved`: where it was made.
struct Begins {
  bool moved = false;
  Vec3 at{0, 0, 0};
  bool turned = false;  // else it faces as it did
  double yaw = 0;
};
// Fills `m` with the movement from `m.from_s` on, `seconds` of the world's long (negative: its
// own). `fires` gets when it shoots, by the same seconds. What is odd about it there is said in
// `odd`, each once.
void lay_motion(const Stage& stage, const Motion& motion, const Begins& begins,
                const Figure* figure, double seconds, Move& m, std::vector<double>& fires,
                std::vector<std::string>& odd);

}  // namespace ge::movie
