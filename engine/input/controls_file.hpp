// A RECORDING OF THE PLAYER'S CONTROLS as a file (`.controls`, docs/input.md § Your controls
// recorded): where the player stood, and everything their hands did from there, frame by frame. A
// demo keeps what was seen; this keeps what was DONE, so the running game can do it again
// (controls_tape.hpp plays it, platform/controls_deck.hpp is a game's console commands for it).
//
// IT IS TEXT A PERSON READS AND CHANGES, a line for what happened and no line without a use:
//
//   ge-controls 1
//   map: dm3                          what the game says of the start: the map, and whatever else
//   skill: 1                          it needs to start the same (`<name>: <value>`)
//   set sensitivity 3                 a setting that was not at its default
//   bind w +forward                   what a key did; `bind -console tab ...` in another mode
//   alias jumpshot +jump;wait;+attack
//   start 480 -352 88 look 0 90 move 0 0 0     the place, the view (pitch yaw), the speed
//
//   idle 6.94 6.95 6.94               pictures in which nothing happened: how long each took, ms
//   6.94 press w                      a picture in which something did, its length first
//   mouse 6.94:12,-3 6.95:10,-2       pictures in which only the mouse moved: length, right, down
//   6.94 mouse 9 0; press mouse_left @2.5     several things, in order; @: that long before its end
//   player 480.2 -350 88 look 0 91 move 0 200 0    where the player had come to: to check against
//   6.95 release w; release mouse_left
//   end                               it was stopped; without it, it was cut short (a crash)
//
// CHANGING IT: a deleted line takes its time with it, so what is left still follows on. Written by
// hand, `wait 500` is half a second of even pictures and a line may leave its length out (10 ms).
// `#` begins a comment. The `player` lines only tell how far a play-back strayed: they may go.
// The other things a line may hold: `repeat w`, `type h`, `wheel 0 1`, `mouse 0 0 at 640 360` (the
// pointer), `focus lost`, `focus back`, `size 1280 720`, and for pads and touch the event log's own
// words (event_log.hpp): `device 3 gamepad ...` as it is plugged in, `event 3 pad_axis left_x 0.5`.
//
// A picture's mouse is one movement between two presses, however many the mouse sent. Times are
// kept to a microsecond of the recording, so nothing adds up.
//
// IT HOLDS NO PASSWORDS from the settings (`secret_setting`), but every key pressed while it ran:
// what was typed in the console or the chat is in it (`typed`).
//
// ge:summary A player's controls as a file: the start (map, place, settings) and every event
// ge:keywords controls-recording record-controls control-tape reproduce-bug ge-controls input
// ge:keywords keys mouse timing placement start-position map settings binds aliases human-readable
// ge:keywords read_controls controls-writer tidy_controls editable trim secret_setting typed
// ge:keywords cut-short
// ge:skill input
// ge:test tests/input_controls_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "input/event_log.hpp"

namespace ge::input {

// Where the player is: position, view angles in degrees (pitch, yaw, roll) and velocity.
struct ControlsPlace {
  std::array<double, 3> at{}, angles{}, velocity{};
};
// How far apart two places are, in the game's units.
double apart(const ControlsPlace& a, const ControlsPlace& b);

struct ControlsBind {
  std::string mode, key, command;
};

// What a recording starts from.
struct ControlsStart {
  std::vector<std::pair<std::string, std::string>> facts;  // in the order given
  std::vector<std::pair<std::string, std::string>> settings;
  std::vector<ControlsBind> binds;
  std::vector<std::pair<std::string, std::string>> aliases;
  std::optional<ControlsPlace> place;

  std::string_view fact(std::string_view name) const;  // "" when it has none
  void set_fact(std::string_view name, std::string_view value);
};

// What the window did in a frame beside the devices.
struct WindowMoment {
  bool focus_lost = false, focus_gained = false;
  int width = 0, height = 0;  // the new size in pixels, when it changed
  bool any() const { return focus_lost || focus_gained || width > 0; }
};

struct ControlsFrame {
  uint64_t t_ns = 0;  // since the recording began
  Queue q;            // its events' times on the same clock
  WindowMoment window;
  std::optional<ControlsPlace> place;
  int line = 0;  // the file's line it came from, when it was read
};

struct ControlsFile {
  ControlsStart start;
  std::vector<ControlsFrame> frames;
  bool complete = false;  // it was stopped, not cut short
};

// The file as it is written: a header, then a picture at a time, each on the disk as it ends.
class ControlsWriter {
 public:
  std::string begin(const ControlsStart& start);
  std::string frame(const ControlsFrame& f);
  std::string end();

 private:
  std::string close_run();
  DeviceId number(const Event& e);

  char run_ = 0;  // the run of pictures a line is open on: idle, mouse, none
  int in_run_ = 0;
  uint64_t last_us_ = 0;
  float x_ = 0, y_ = 0;
  std::map<DeviceId, DeviceId> numbers_;  // the devices besides the keyboard and the mouse
};
std::string write_controls(const ControlsFile& file);

// False with `error` (the line and what to do) when it is no recording or a line does not read.
bool read_controls(std::string_view text, ControlsFile& file, std::string& error);

// One line of the head (`map: dm3`, set, bind, alias, start) into `start`: false when it does not
// read; `mine` false when it is none of the head's.
bool read_controls_start(std::string_view line, ControlsStart& start, bool& mine);

// THE NOISE TAKEN OUT, nothing played differently: the keys' binds and the aliases no key pressed
// here reaches, the console opened at the end to type the command that stopped it, and the
// keys bound to a `controls_` command (the one that started or stopped it). A key
// pressed that was bound to nothing says so. `key_name` names a keyboard key as the binds do
// (console::usage_key), empty for none.
void tidy_controls(ControlsFile& file, std::string_view (*key_name)(uint16_t usage));

// Whether a setting of this name holds a password or a key, which no recording keeps.
bool secret_setting(std::string_view name);

// WHAT A RECORDING SHOWS, for whoever looks for the bug in it.
struct ControlsSummary {
  double seconds = 0;
  int frames = 0;
  int keys = 0, clicks = 0, motions = 0;  // presses, and frames the mouse moved in
  double mouse_x = 0, mouse_y = 0;        // the mouse's whole way, in counts
  bool typed = false;                     // text went into a console, a chat or a name
  // The longest frame: when it began, how long, and what came in during it.
  double longest_at = 0, longest = 0;
  bool longest_moved = false, longest_pressed = false;
};
ControlsSummary summarize(const ControlsFile& file);

}  // namespace ge::input
