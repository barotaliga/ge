// CONTROLS WORKED OUT FROM A MOVEMENT (docs/input.md § Another player's controls): a recording of a
// match often holds where a player was and how they looked, and not the keys they pressed. This
// finds keys that would have taken them the same way: at every step of time it moves a body by
// each choice of keys with the GAME'S OWN movement, holds each against where the player really
// was, and carries the best few on. So a run up, a jump and its turn in the air come out as keys a
// person could press, and how far the body strays is known, not guessed.
//
// WHAT NO KEY EXPLAINS (a blast, a lift, a shove, a teleporter) shows as a sudden distance: the
// body is then set where the player was and the search goes on from there; `moved` counts them.
//
// The game gives one function: a body, the keys and the view for so long, and where that takes it.
// It is called up to `kBeam` * 18 times a step, on the caller's thread.
//
// ge:summary Finds the keys that would move a player along a known path, by the game's own movement
// ge:keywords controls-fit worked-out-controls infer-keys inverse-movement beam-search demo path
// ge:keywords usercmd reconstruct movement-solver wasd
// ge:skill input
// ge:test tests/input_controls_watch_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "input/controls_file.hpp"

namespace ge::input {

// The keys of a step: each of the two ways -1, 0 or 1. `held` are the buttons (`kWatchJump`...).
struct FitKeys {
  int8_t forward = 0, side = 0;
  uint32_t held = 0;
  bool operator==(const FitKeys&) const = default;
};

struct FitBody {
  ControlsPlace place;
  bool on_ground = false;
  // The game's own part of the state: whether the jump key is still held, a landing's timer.
  // Bodies whose own parts differ are kept apart.
  std::array<double, 8> own{};
};
// `body` moved with `keys` for `seconds`, looking along its `place.angles`.
using FitStep = std::function<FitBody(const FitBody& body, const FitKeys& keys, double seconds)>;

inline constexpr int kBeam = 16;
// Farther from the path than this in one step, and it was no key that moved him.
inline constexpr double kShoved = 16.0;

class ControlsFit {
 public:
  void begin(const FitBody& body, FitStep step);
  // The next step: he came to `to` (its angles and speed count too) in `seconds`, with `known` of
  // the buttons held. `at_once`: he was moved there, not by his legs (a teleporter, a new life).
  void step(const ControlsPlace& to, double seconds, uint32_t known, bool at_once);
  // The keys of every step, in order.
  std::vector<FitKeys> keys() const;
  double worst() const { return worst_; }  // the farthest the body strayed, moved spots apart
  int moved() const { return moved_; }

 private:
  struct Node {
    FitBody body;
    FitKeys keys;
    double cost = 0;
    int32_t from = -1;  // its place in `trail_`
  };
  struct Step {
    int32_t from = -1;
    FitKeys keys;
  };
  FitStep step_;
  std::vector<Node> beam_, tried_;
  std::vector<Step> trail_;
  double worst_ = 0;
  int moved_ = 0;
};

}  // namespace ge::input
