// THE FRAMES A RECORDING IS DRAWN BETWEEN: what a game hands the engine of each frame it reads
// (its time, the view and the moving players and things), the few frames held around the picture's
// time, when two of them may be drawn between, and the clocks that keep uneven frames even
// (docs/replays.md § Drawing between frames). blend_picture.hpp draws the picture from them.
//
//   - `FrameRing` holds four frames: the one before (`prior`), the two the picture sits between
//     (`older`, `newer`) and, when the game read one ahead from a copy of its reader, the one
//     after (`ahead`). Two may be drawn between when no seek came between them, more than one
//     frame has been read, both are on one level and the newer is later; a frame ahead counts when
//     the level is loaded, it is on the newer frame's level and at most a quarter second after it.
//   - `carries_player` and `carries_thing` say whether a body is the same body in both frames.
//   - `EvenTime` evens a client recording's coarse stamps into a steady time.
//   - `settle_player_offsets` works out each player's own time offset from its speed and its move.
//   - `ThingStrides` glides a body that moves in steps (a monster walking) across the whole gap
//     between two of its steps, not across a single frame span.
//
// ge:summary Frames a recording is drawn between: the held frames, when they meet, same-body
// ge:summary rules, the steady clock, players' own clocks, things' strides
// ge:keywords replay blend interpolate frames ring prior older newer ahead respawn gib steady-clock
// ge:keywords own-clock stride stepping monster level seek quarter-second
// ge:skill replay
// ge:test tests/replay_blend_frames_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace ge::replay {

using Vec3f = std::array<float, 3>;

// A moving thing as one frame has it.
struct BlendThing {
  Vec3f place{};
  Vec3f angles{};
  int32_t model{0};
  bool present{false};
};

// A player as one frame has it; the game says what its own flags mean (a corpse, a gib).
struct BlendPlayer {
  Vec3f place{};
  Vec3f angles{};
  Vec3f velocity{};
  double own_clock{0};  // s ahead (+) or behind (-) of the frame's time; settle_player_offsets
  bool present{false};
  bool velocity_read{false};
  bool view_set{false};  // the server set that player's view in this frame
  bool corpse{false};
  bool gibbed{false};
};

// The moving parts of one frame.
struct BlendFrame {
  double time{0};
  int32_t level{0};     // a count that changes with the map
  int32_t watched{-1};  // the player (or, in one player's own recording, the thing) followed
  bool intermission{false};
  bool view_toggle{false};  // a game's own view switch (a flip draws nothing of the view between)
  Vec3f eye{};
  Vec3f view_angles{};
  Vec3f view_velocity{};
  bool view_velocity_read{false};
  float fov{0};
  float view_height{0};  // the eye above the followed body's place
  std::vector<BlendThing> things;
  std::vector<BlendPlayer> players;
  std::shared_ptr<const void> extra;  // the game's own scene, drawn by its hooks
};

// The longest span frames are drawn across, s.
inline constexpr double kLongestSpan = 0.25;

// Whether `a` (the earlier frame) and `b` show the same player, to be drawn between.
bool carries_player(const BlendPlayer& a, const BlendPlayer& b);
// Whether `a` and `b` show the same thing, to be drawn between.
bool carries_thing(const BlendThing& a, const BlendThing& b);

class FrameRing {
 public:
  // A newly read frame; `cut` when a seek came before it.
  void push(BlendFrame frame, bool cut);
  // The frame after the newer one, read from a copy of the game's reader.
  void peek(BlendFrame frame, bool level_loaded);

  const BlendFrame* prior() const { return prior_ ? &*prior_ : nullptr; }
  const BlendFrame* older() const { return older_ ? &*older_ : nullptr; }
  const BlendFrame* newer() const { return newer_ ? &*newer_ : nullptr; }
  const BlendFrame* ahead() const { return ahead_ ? &*ahead_ : nullptr; }
  BlendFrame* newer_mut() { return newer_ ? &*newer_ : nullptr; }
  BlendFrame* ahead_mut() { return ahead_ ? &*ahead_ : nullptr; }

  bool pair_meets() const { return pair_; }         // older and newer may be drawn between
  bool prior_meets() const { return prior_pair_; }  // prior and older may
  bool ahead_meets() const { return ahead_ok_; }    // the frame ahead may be drawn towards

  // The fraction of the way from older to newer at `time`: 1 when they do not meet or their span
  // is not above zero and at most `kLongestSpan`.
  float fraction_at(double time) const;

 private:
  std::optional<BlendFrame> prior_, older_, newer_, ahead_;
  int64_t read_ = 0;
  bool pair_ = false;
  bool prior_pair_ = false;
  bool ahead_ok_ = false;
};

// The span between two frames when it is above zero and at most `kLongestSpan`; else none.
std::optional<double> usable_span(const BlendFrame& earlier, const BlendFrame& later);

// A coarse stamp evened into a steady time: a pace learnt from the stamps' gaps, small errors
// folded in slowly, a stall or a jump taken as it is. Copy it to peek.
class EvenTime {
 public:
  double feed(double stamp);
  std::optional<double> time() const { return time_; }

 private:
  std::optional<double> time_;
  std::optional<double> pace_;
  double last_stamp_ = 0;
};

// Each player's own clock in `newer` from its move since `older` (both read with velocities).
void settle_player_offsets(const BlendFrame& older, BlendFrame& newer);

// A thing's stride: where it set off and how long a step lasts.
struct ThingStride {
  double start{0};
  Vec3f place{};
  Vec3f angles{};
  double length{0.1};
  double last_move{0};
  bool stepping{false};
};

// The strides of a recording's things, advanced once a frame.
class ThingStrides {
 public:
  // After `ring` took a frame. Things below `first` are player slots and never stride.
  void advance(const FrameRing& ring, bool enabled, int first);
  // A thing's place and angles on its stride at `time` toward `target`; none when it is not on one.
  std::optional<std::pair<Vec3f, Vec3f>> pose(size_t index, const BlendThing& target,
                                              double time) const;

 private:
  std::vector<ThingStride> strides_;
};

}  // namespace ge::replay
