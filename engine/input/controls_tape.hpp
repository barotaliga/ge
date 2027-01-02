// THE CONTROLS TAPE: a player's controls recorded as they come in, and played back in the devices'
// place (docs/input.md § Your controls recorded). Both sit right behind the backend: each frame's
// queue of events passes through on its way to the game, so everything above it (binds, menus, the
// console, a game's own mouse code) does what it did, and no game has a second way in.
//
// RECORDING (`ControlsRecorder`): what is held as it begins is written as pressed in the first
// frame, then each frame as it came: its time, its events with their own times, what the window
// did, and four times a second where the player is.
//
// PLAYING (`ControlsPlayer`), at one of three paces:
//   frames  one recorded frame a drawn frame, at the time it had (never sooner), and the game's
//           clock is the recording's: the same frame times and the same input in each, whatever
//           this machine draws at. The default: it follows the player's path the closest.
//   clock   by the wall clock: a drawn frame gets everything recorded up to now, and the game's
//           clock is the real one. For a fault that depends on what this machine does meanwhile.
//   fast    as `frames`, without waiting: a lab, a test, a machine with no one at it.
// As it begins, what the player holds now is let go; as it ends, what the recording held is. The
// recording's devices have numbers of their own (`kTapeDevice` up), apart from the ones plugged in.
//
// WHAT CAN STILL DIFFER is what the input does not decide: other players and bots, a game's random
// numbers when it cannot start them alike, and anything the game reads off the real clock. So the
// place is held against the recorded one as it goes (`ControlsDrift`), and says when they parted.
//
// ge:summary The controls tape: a player's input recorded live and played back in its place
// ge:keywords controls-tape record play playback reproduce input-playback drift pace clock
// ge:keywords controls-recorder controls-player frame-locked real-time held-keys release_held
// ge:skill input
// ge:test tests/input_controls_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "input/controls_file.hpp"
#include "input/state.hpp"

namespace ge::input {

inline constexpr DeviceId kTapeDevice = 1u << 20;
inline constexpr uint64_t kPlaceEveryNs = 250'000'000;
// Farther from the recorded place than this and the play-back has left the player's path.
inline constexpr double kOffPath = 1.0;

// Everything `s` holds (its devices, keys, buttons, axes, the pointer's place) as events at `t_ns`.
void press_held(const InputState& s, uint64_t t_ns, Queue& q);
// Everything `s` holds let go; its devices stay plugged in.
void release_held(const InputState& s, uint64_t t_ns, Queue& q);

class ControlsRecorder {
 public:
  // `t0_ns`: the game's clock at the frame before the first one recorded; `held` the state then.
  void begin(const ControlsStart& start, const InputState& held, uint64_t t0_ns);
  // A frame as the backend gave it. `now_ns` the game's clock; the queue's own clock is its
  // `read_ns`. `place` where the player is before this input, or null.
  void frame(uint64_t now_ns, const Queue& q, const WindowMoment& window,
             const ControlsPlace* place);
  // `last`: where the player came to, or null.
  void end(const ControlsPlace* last = nullptr);
  // The text written since it was last taken, to append to the file.
  std::string take();
  double seconds() const { return static_cast<double>(last_ns_) * 1e-9; }
  bool typed() const { return typed_; }

 private:
  ControlsWriter writer_;
  std::string text_;
  InputState held_;
  uint64_t t0_ns_ = 0, last_ns_ = 0, next_place_ns_ = 0;
  bool first_ = true, typed_ = false;
};

enum class ControlsPace : uint8_t { frames, clock, fast };

struct ControlsDrift {
  int places = 0;    // recorded places held against the player's
  double worst = 0;  // the farthest apart, and when
  double worst_at = 0;
  double last = 0;      // at the last recorded place
  double left_at = -1;  // when it first passed `kOffPath`; -1 never
};

class ControlsPlayer {
 public:
  // `file` outlives the player. `live`: what the player holds now. `clock_ns` the game's clock and
  // `wall_ns` the real one at the frame before the first one played.
  void begin(const ControlsFile& file, ControlsPace pace, const InputState& live, uint64_t clock_ns,
             uint64_t wall_ns);
  // The wall time the next frame is due (0: now): the caller waits for it, then calls `frame`.
  uint64_t due_ns() const;
  // The next frame's input into `q` (cleared first). `wall_ns` the real clock now; `place` where
  // the player is, or null. Returns the game's clock for this frame. After the last one `done()`.
  // `pictures` (not at `ControlsPace::clock`): 0 holds the recording for as long as its next
  // picture is, nothing pressed or let go; 2 gives two of its pictures in the time of one
  // (controls_follow.hpp).
  uint64_t frame(uint64_t wall_ns, Queue& q, WindowMoment& window, const ControlsPlace* place,
                 int pictures = 1);
  // Ends it, wherever it is: what the recording held is let go into `q` and its devices go.
  void end(uint64_t wall_ns, Queue& q);

  bool done() const { return next_ >= file_->frames.size(); }
  double seconds() const { return static_cast<double>(at_ns_) * 1e-9; }  // into the recording
  size_t next() const { return next_; }                                  // the picture due next
  const ControlsDrift& drift() const { return drift_; }

 private:
  void take_frame(const ControlsFrame& f, uint64_t wall_ns, uint64_t age_ns, Queue& q,
                  WindowMoment& window, const ControlsPlace* place);

  const ControlsFile* file_ = nullptr;
  ControlsPace pace_ = ControlsPace::frames;
  InputState tape_, live_;
  size_t next_ = 0;
  uint64_t clock0_ns_ = 0, wall0_ns_ = 0, at_ns_ = 0;  // the clocks at the recording's zero
  bool first_ = true;
  ControlsDrift drift_;
};

}  // namespace ge::input
