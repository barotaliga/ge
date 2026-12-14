// A RECORDING'S PICTURE BETWEEN ITS FRAMES: the newest frame copied with its moving parts placed
// at the picture's time (docs/replays.md § Drawing between frames). Nothing the game holds is
// changed: what comes back is a copy.
//
//   - A player the rule carries (`carries_player`) has the place drawn between, and the angles
//     too unless the server set that view in the newer frame. With the curve on and the speed
//     read, the player runs on an own clock: before the older frame's own time, between the frame
//     before and the older; past the newer's, between the newer and the one ahead.
//   - A thing the rule carries has its place and angles drawn between, or rides its stride
//     (`ThingStrides`) when it steps now and then.
//   - With the curve on and the frames at least 0.02 s apart, values ride the cubic through the
//     frames either side (blend_curve.hpp); else a straight line.
//   - The view: nothing of it at an intermission, when the followed body changed or when the
//     game's view switch flipped. Else the field of view straight, the eye from the followed body
//     (or the eye itself, within 150 units), the angles on the curve unless the server set them,
//     and the velocity straight when both frames read it.
//   - The game's own scene: drawn between by its hook while the fraction is below 1, carried on
//     past the newer frame by another.
//
// ge:summary A recording's picture between frames: players, things, strides, the view and the
// ge:summary game's own scene placed at the picture's time
// ge:keywords replay blend picture interpolate draw between frames player thing view eye fov curve
// ge:keywords own-clock stride extra-scene hook counts
// ge:skill replay
// ge:test tests/replay_blend_picture_test.cpp
#pragma once

#include <functional>

#include "replay/blend_frames.hpp"

namespace ge::replay {

struct BlendSettings {
  bool curve{true};      // the cubic through the frames either side
  bool strides{true};    // things that step now and then glide over their step
  bool own_view{false};  // one player's own recording: the followed body is a thing
};

// The frames round a span as the game's own scene sees them.
struct SceneSpan {
  const BlendFrame* prior = nullptr;  // used by the curve, else null
  const BlendFrame* older = nullptr;
  const BlendFrame* newer = nullptr;
  const BlendFrame* ahead = nullptr;  // used by the curve, else null
  float k_before = 1;
  float k_after = 1;
};

struct SceneHooks {
  // The game's scene between `span.older` and `span.newer` at `f`, into `out` (kept and reused).
  std::function<void(const SceneSpan& span, float f, std::shared_ptr<const void>& out)> between;
  // The newer scene carried on `past_s` past its frame, into `out`.
  std::function<void(const BlendFrame& newer, double past_s, std::shared_ptr<const void>& out)>
      carry;
};

struct BlendCounts {
  float fraction{1};
  int players_snapped{0};  // drawn at the newer frame by the rule
  int things_snapped{0};
};

// The picture at `time` from `ring` (its newer frame must be held).
BlendFrame picture_at(const FrameRing& ring, const ThingStrides& strides, double time,
                      const BlendSettings& settings, const SceneHooks& hooks,
                      BlendCounts* counts = nullptr);

}  // namespace ge::replay
