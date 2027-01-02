// A MOVEMENT OUT OF A RECORDING OF SOMEBODY'S CONTROLS (input/controls_file.hpp): one's own run, a
// stretch of a demo (`controls cut`) or a movement script's (`controls_play ... record=`) as what
// an actor in a film performs (motion.hpp).
//
// A recording says what the hands did, picture by picture, and only four times a second where the
// player was. Nothing is simulated: between two such places the way is worked out from the speeds
// at both ends. A fall is a fall by the game's gravity, so where a jump left the ground and came
// down is found though neither was written. The view turns as the mouse did, its counts held to
// the view at both ends, whatever the sensitivity. Close to what was played, not the same bits.
//
// It counts on the height being the third number and on yaw turning left, as the classic shooters
// have them.
//
// ge:summary A controls recording turned into a film's movement: the way, jumps, turns and shots
// ge:keywords movie motion controls-to-film controls film converter motion_of starter_film jump
// ge:keywords take-off landing view-from-mouse gravity
// ge:skill movie input
// ge:test tests/movie_motion_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "input/controls_file.hpp"
#include "movie/motion.hpp"

namespace ge::movie {

struct MotionWishes {
  double from = 0, to = 1e9;  // the recording's seconds
  double gravity = 0;         // units a second a second; 0: `sv_gravity` in it, or 800
  double again = 0.8;         // seconds between shots while the fire button stays down
  // A keyboard key's name as the binds have it (console::usage_key).
  std::string_view (*key_name)(uint16_t usage) = nullptr;
};

// False with `error` when the recording does not say where the player was.
bool motion_of(const input::ControlsFile& file, const MotionWishes& wishes, Motion& out,
               std::string& error);

// A film that plays it, to change and go on from: `motion` the movement's file, beside the film's.
std::string starter_film(const Motion& motion, std::string_view title, std::string_view game,
                         std::string_view motion_file);

}  // namespace ge::movie
