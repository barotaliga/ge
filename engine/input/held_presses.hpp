// CLICKS SOMEBODY HOLDS UP. A program beside the game may be let in between the mouse and every
// window (a window snapper on a Mac), and each press then waits for it while the movement behind it
// waits too: the view stops at every click though the game draws on evenly. A press that was made
// well before the queue was last read, and was not in it, was held by someone else: the game's own
// long pictures do not count, since the queue was not read during them.
//
//   if (held.see(q)) say it          true once, when several presses in a row were held
//
// ge:summary Tells when another program holds the mouse's presses up on their way to the game
// ge:keywords late-press held-click event-tap window-snapper input-lag mouse-freeze troubleshooting
// ge:skill input
// ge:test tests/input_held_presses_test.cpp
#pragma once

#include <cstdint>

#include "input/event.hpp"
#include "input/state.hpp"

namespace ge::input {

class HeldPresses {
 public:
  bool see(const Queue& q) {
    for (const Event& e : q.events) {
      if (e.type != EventType::mouse_button || e.v[0] == 0) continue;
      row_ = last_read_ns_ > e.t_ns + kHeldNs ? row_ + 1 : 0;
    }
    last_read_ns_ = q.read_ns;
    if (said_ || row_ < kInARow) return false;
    said_ = true;
    return true;
  }

 private:
  static constexpr uint64_t kHeldNs = 20'000'000;  // past the read that should have had it
  static constexpr int kInARow = 4;
  uint64_t last_read_ns_ = 0;
  int row_ = 0;
  bool said_ = false;
};

}  // namespace ge::input
