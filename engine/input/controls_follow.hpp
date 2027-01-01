// A RECORDED WAY FOLLOWED (docs/input.md § A way followed): controls played so that the player goes
// where the recording went, for a way worth having for its own sake: one learnt from a demo, one
// put on a key. Played exactly (controls_tape.hpp) a small difference at the start, a push or a
// step taken otherwise grows until he runs into a wall beside the door; followed, it is made good
// as a person would, and what cannot be made good ends it.
//
// BEFORE EACH PICTURE the player's place is held against where the recording was then:
//   beside the way  the view is turned a little (at most `kFollowTurn` degrees, and back again), so
//                   the same keys take him back to it, on the ground and in the air
//                   What keeps drifting him to one side is summed up and steered against, so he
//                   walks on the way and not a few units beside it
//   behind it       the picture is held: the keys stay as they are a picture longer, so a jump
//                   comes at the edge he runs to and not at the moment it had
//   ahead of it     two pictures are given at once, when no key changes in them
//   far off it      `kFollowFar` units for `kFollowPatience` seconds, and it is `lost`: a door was
//                   shut, a lift was away, someone stood in the way. Better than a run at a wall.
// Between two places of the file the way is a curve through both with the speeds he had. A
// teleporter's two ends have no way between them, and nothing is held against it there; it sets his
// view, so the turn he was steered by is gone with it.
//
// THE KEYS AND THE SHOTS ARE THE RECORDING'S, but not to the degree: a fault that is to come back
// exactly is played without it.
//
// ge:summary Plays recorded controls while steering the player back to the recorded way
// ge:keywords controls-follow follow steer-back correct-path keep-to-path natural-movement
// ge:keywords drift-correction lost way-blocked stuck learnt-move play-from-demo
// ge:skill input move-scripts
// ge:test tests/input_controls_follow_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "input/controls_tape.hpp"
#include "input/move_script.hpp"

namespace ge::input {

inline constexpr double kFollowTurn = 10;
inline constexpr double kFollowFar = 64;
inline constexpr double kFollowPatience = 0.25;
// The farthest from the way's start that it may be begun from where the player stands.
inline constexpr double kFollowStart = 48;

class ControlsFollow {
 public:
  // `file` as the player got it, and outliving this.
  void begin(const ControlsFile& file, ControlsPace pace);
  // In the place of `player.frame`: the next picture, corrected by how the player stands now.
  uint64_t frame(ControlsPlayer& player, uint64_t wall_ns, Queue& q, WindowMoment& window,
                 const ControlsSense& sense);

  bool lost() const { return far_for_ > kFollowPatience; }
  double off() const { return off_; }  // how far from the way he is now
  // Where the recording was `seconds` into it; none before its first place, after its last one and
  // between a teleporter's ends.
  std::optional<ControlsPlace> way(double seconds) const;

 private:
  struct Spot {
    double t = 0;
    ControlsPlace place;
  };
  void steer(const ControlsPlace& to, const ControlsPlace& is, double seconds);
  int pictures(const ControlsPlayer& player, const ControlsPlace& to, const ControlsPlace& is,
               double seconds);

  const ControlsFile* file_ = nullptr;
  ControlsPace pace_ = ControlsPace::frames;
  std::vector<Spot> spots_;
  double turned_ = 0, want_ = 0;  // degrees to his left of where the recording looks: now, next
  double off_ = 0, far_for_ = 0;
  std::array<double, 2> drift_{};  // units along x and y steered for beside the error itself
  int since_slip_ = 0;
  bool first_ = true;
};

}  // namespace ge::input
