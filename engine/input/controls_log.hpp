// WHAT HAPPENS WHILE CONTROLS PLAY, a line for each thing, to follow in a terminal and to grep
// (`controls_play <file> log`, docs/input.md § The log). Every line begins `controls` and the
// seconds into it:
//
//   controls 1.200 line 14: hold w                    the file's line that begins now
//   controls 1.250 at 480.2 -350.0 88.0 look 0.0 90.0 speed 320 up 0 ground health 100 holding w
//   controls 1.610 left the ground at 480.0 -120.0 88.0, speed 320, up 270
//   controls 2.300 landed at 480.0 96.0 88.0: 0.69 s in the air, 216 across, 0 up
//   controls 2.310 hurt 10, health 90, in lava
//   controls 3.000 stuck at 480.0 96.0 88.0: no way made in 0.5 s, holding w
//   controls 3.000 bound to nothing: w              (a key he holds that does nothing)
//   controls 3.400 moving again at ...
//   controls 4.000 entered water at ... | left water at ... | carried to ... (a teleporter) | died
//
// It is told how the player stands before every picture, so it works the same in every game.
//
// ge:summary The log of a controls play-back: place, speed, landed, hurt, died, stuck, by time
// ge:keywords controls-log verbose log landed left-the-ground hurt died stuck entered teleported
// ge:keywords follow-player play-back-log movement-log airborne grep
// ge:skill input
// ge:test tests/input_move_script_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "input/move_script.hpp"

namespace ge::input {

class ControlsLog {
 public:
  // Where the player is, every this many seconds (0: only what happens).
  explicit ControlsLog(double every = 0.25) : every_(every) {}
  // The player before the picture at `t` seconds; `holding` the names of what is down.
  // Whether he is found stuck in this one.
  bool frame(double t, const ControlsSense& s, std::string_view holding);
  // A line of the caller's: a script's step, a recording's press.
  void say(double t, std::string_view what);
  // The lines since they were last taken.
  std::vector<std::string> take();

 private:
  double every_, next_ = 0;
  bool first_ = true;
  double last_t_ = 0, health_ = 0;
  ControlsPlace last_, took_off_, rested_;
  double took_off_at_ = 0, rested_at_ = 0;
  bool air_ = false, told_air_ = false, dead_ = false, stuck_ = false;
  std::string in_;
  std::vector<std::string> lines_;
};

}  // namespace ge::input
