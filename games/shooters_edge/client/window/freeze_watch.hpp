// THE PICTURE STOOD STILL, AND WHY: a frame of a level that took a quarter of a second or more says
// so in the console by itself, with what the frame was doing, so a freeze a player meets once in
// his own play can be read afterwards. Nothing is said while a level loads or a menu's page is
// made.
//
//   watch.passes(world_stats(*world));                 // each frame drawn
//   watch.acquired(ms, got);  watch.waited(ms);  watch.presented(ms);  watch.read(ms);
//   if (std::string line = watch.frame(facts); !line.empty()) console.print(line);   // the next
//   one
//
// The line tells where the time went (the wait for the screen's next picture, for the graphics
// card, handing the picture over), whether the screen gave none, how long before it the fire key
// went down, what was drawn for the first time (a graphics driver readies a thing at its first
// draw), and whether the window's focus or hold on the mouse changed.
//
// ge:summary A long frame in a level tells the console what it waited for and what was new in it
// ge:keywords freeze stall hitch long-frame slow-frame first-shot frame-acquire drawable first-draw
// ge:keywords freeze-watch trace diagnose picture-froze
// ge:skill debug perf
// ge:test tests/shooters_edge_freeze_watch_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace shooters_edge::client {

// What the frame loop knows once a frame's input is read; `frame_s` the time since the last one's.
struct FreezeFacts {
  double frame_s = 0;
  bool in_level = false;         // a level is shown and none is loading
  bool screen_changing = false;  // full screen entered, left or changed, or a display came or went
  bool fire = false;             // the fire key or button is down
  bool focused = true;
  bool mouse_held = false;
  bool mouse_moved = false;  // some of the input is the mouse's motion
  size_t events = 0;         // the input read this frame
};

class FreezeWatch {
 public:
  static constexpr double kFrozenS = 0.25;
  static constexpr int kSettled = 3;     // frames of a level before one is judged
  static constexpr int kMostLines = 20;  // a run: a machine this slow all the time is told no more

  // A pass that drew something this frame.
  void pass(std::string_view name);
  void waited(double ms) { now_.wait_ms += ms; }  // for the graphics card and the frame cap
  void acquired(double ms, bool got);             // the screen's next picture; `got`: it gave one
  void presented(double ms) { now_.present_ms += ms; }
  void read(double ms) { now_.read_ms += ms; }  // the system's input events taken in
  // The frame before this one is over. The console's line when it froze, else empty.
  std::string frame(const FreezeFacts& facts);

 private:
  struct Spent {
    double wait_ms = 0, acquire_ms = 0, present_ms = 0, read_ms = 0;
    bool refused = false;
  };
  Spent now_;
  std::set<std::string, std::less<>> seen_;           // the passes ever drawn
  std::vector<std::pair<std::string, int64_t>> new_;  // and the last frames' first ones
  int64_t frame_ = 0, fire_frame_ = -1;
  double clock_s_ = 0, fire_s_ = 0, moved_s_ = -1;
  int settled_ = 0, lines_ = 0;
  bool fire_ = false, focused_ = true, mouse_held_ = false;
};

}  // namespace shooters_edge::client
