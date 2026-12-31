// A MOVEMENT SCRIPT (`ge-moves 1`, docs/input.md § Movement scripts): moves written from nothing,
// played on the game's own player through his keys and his mouse. A recording (controls_file.hpp)
// says what was done picture by picture; a script says what to do until something is so, and the
// runner looks where the player is before every picture, so it holds on another machine, in another
// game's physics and after a change to the map. `controls_play` takes either file.
//
//   ge-moves 1
//   map: e1m3                         the head is a recording's: map and facts, `set`, `bind`,
//   set m_accel 0                     `alias`, `start x y z look pitch yaw` (none: where the map
//   bind w +forward                   puts him)
//   bind space +jump
//   start 480 -352 88 look 0 90
//
//   hold w                            keys and buttons (w, space, mouse_left) down, several at once
//   until y > -120 for 4              wait until it is so; not so in 4 s (5 when not said): it
//   fails tap space                         down and up again (50 ms, or `tap space 200`) until air
//   turn 90 0 over 400 meanwhile      right and down in degrees, in 400 ms, the next lines at once
//   until ground and y > 40
//   release w                         or `release all`
//   look 10 45 over 300               the view to a pitch (down) and a yaw
//   face 512 -200 64                  the view to a point; with x and y alone the pitch stays
//   track 512 -200                    the same, and kept on it until the next look, turn or face
//   wait 500                          ms
//   check health > 80                 fails at once when it is not so
//   say over the lava                 a line of its own in the log
//   run screenshot over               a console command
//   repeat 4 ... next                 the lines between, four times
//   pictures 10                       each picture's length in ms from here on (10 when not said)
//   end                               may be left out
//
// WHAT `until` AND `check` READ, several joined with `and`: `x` `y` `z` `speed` (along the ground)
// `up` (the upward speed) `health` `pitch` `yaw` with `>` or `<`; `near x y [z] within r`;
// `ground` `air` `still` `dead` `dry` `in water|slime|lava`. A `hold` lasts until its `release`.
//
// ge:summary Movement scripts: moves written as text and run on the player by where he is
// ge:keywords move-script movement-script ge-moves write-moves hold tap turn look face track until
// ge:keywords read_moves move-runner jump-across lava macro scripted-player agent-plays aim
// ge:keywords degrees_a_count controls-sense
// ge:skill input
// ge:test tests/input_move_script_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "input/controls_tape.hpp"

namespace ge::input {

// The player as he stands before a picture. Yaw grows to his left and pitch downward.
struct ControlsSense {
  ControlsPlace place;
  double eye = 0;  // how far above `place` he sees from
  bool on_ground = false, dead = false;
  std::string_view in;  // what he is in: "", water, slime, lava
  double health = 0;
  // The degrees a mouse count turns his view to the right and down with the settings in force
  // (negative: inverted; 0: the mouse does not turn it that way now).
  std::array<double, 2> degrees_a_count{};
};

struct MoveButton {
  bool mouse = false;
  uint16_t code = 0;
  std::string name;
};

struct MoveTest {
  enum class Kind : uint8_t { more, less, near, ground, air, still, dead, dry, in };
  Kind kind = Kind::ground;
  char of = 0;  // more, less: x y z s(peed) u(p) h(ealth) p(itch) w (yaw)
  double than = 0;
  std::array<double, 3> at{};
  bool flat = false;  // near: x and y alone
  std::string liquid;
};

struct MoveStep {
  enum class Kind : uint8_t {
    hold,
    release,
    tap,
    wait,
    until,
    check,
    turn,
    look,
    face,
    track,
    say,
    run,
    pictures
  };
  Kind kind = Kind::wait;
  int line = 0;
  std::string words;                // as written
  std::vector<MoveButton> buttons;  // release with none: all of them
  double ms = 0;                    // tap, wait, pictures; the turning's length
  double limit = 5;                 // until: seconds
  std::array<double, 3> to{};       // turn: right, down; look: pitch, yaw; face, track: a point
  bool flat = false, meanwhile = false;
  std::vector<MoveTest> tests;
  std::string text;  // say, run
};

struct MoveScript {
  ControlsStart start;
  std::vector<MoveStep> steps;
};

// Whether a file's text is a movement script and not a recording.
bool is_moves(std::string_view text);
// False with `error`: the line, and what it could have been.
bool read_moves(std::string_view text, MoveScript& script, std::string& error);

class MoveRunner {
 public:
  // As `ControlsPlayer::begin`; `fast` and `clock` mean the same.
  void begin(const MoveScript& script, ControlsPace pace, const InputState& live, uint64_t clock_ns,
             uint64_t wall_ns);
  uint64_t due_ns() const;
  // The next picture's input into `q` (cleared first). Returns the game's clock for it.
  uint64_t frame(uint64_t wall_ns, Queue& q, const ControlsSense& sense);
  void end(uint64_t wall_ns, Queue& q);

  bool done() const { return done_; }
  // Why it gave up, with the line; "" while it has not.
  const std::string& failed() const { return failed_; }
  int failed_line() const { return failed_line_; }  // 0 while it has not
  double seconds() const { return static_cast<double>(at_ns_) * 1e-9; }
  // The steps begun in the last picture ("line 14: hold w"), and the commands it asks to run.
  const std::vector<std::string>& began() const { return began_; }
  const std::vector<std::string>& commands() const { return commands_; }
  std::string holding() const;  // the names of what is down now

 private:
  struct Gaze {
    bool on = false, track = false, flat = false;
    std::array<double, 2> from{}, to{};  // pitch, yaw
    std::array<double, 3> point{};
    double begun = 0, over = 0;
    int line = 0;
  };
  struct Down {
    MoveButton button;
    double until = -1;  // a tap's end; -1 held
  };

  bool step(const MoveStep& s, bool fresh, const ControlsSense& sense, Queue& q);
  void press(const MoveButton& b, bool down, Queue& q);
  void gaze(const ControlsSense& sense, Queue& q);
  void fail(const MoveStep& s, const std::string& why, const ControlsSense& sense);

  const MoveScript* script_ = nullptr;
  ControlsPace pace_ = ControlsPace::frames;
  InputState tape_, live_;
  std::vector<Down> down_;
  Gaze gaze_;
  size_t next_ = 0;
  uint64_t clock0_ns_ = 0, wall0_ns_ = 0, at_ns_ = 0, wall_ns_ = 0;
  uint64_t picture_ns_ = 10'000'000;
  double since_ = 0;  // when the step it is on began
  bool first_ = true, fresh_ = true, done_ = false;
  std::string failed_;
  int failed_line_ = 0;
  std::vector<std::string> began_, commands_;
};

}  // namespace ge::input
