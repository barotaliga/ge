// A FIGURE IN MOTION, as every game on this technology moves one: a figure is parts (legs, torso,
// head) hung on tags of the part below, each of the lower two playing a clip of its own. This is
// the arithmetic of that which does not depend on a game's animation table or its rules of turning:
//
// - **A clip** (`FigureClip`) is a run of a part's frames: where it starts, how many, how many of
//   its last frames go round (none: it holds its last), a frame's time and the time it is blended
//   in over when it starts (a game passes one frame's time, or its own blend). Backwards plays it
//   from its end.
// - **A part's clock** (`PartClock`, `run_part`) holds two frames and how much of the older one
//   still shows. A new clip's frames are timed from when the part's coming frame shows plus the
//   clip's blend: before that both frames are the clip's first; then frame k+1 shows whole at
//   start + blend + k frame times, and the share of the older one falls from 1 to 0 between. A clip
//   with no repeat that reaches its end holds there and lets the next start at once; a clock that
//   jumped back more than a fifth of a second is brought to now. `speed` plays every clip faster.
// - **The swing** (`Swing`, `swing`): an angle that follows another only once left more than a
//   slack behind, faster the further behind, and is never left more than a limit behind; angles
//   are kept on the 65536 steps a view's angle is sent in.
// - **The tag chain** (`place_figure`): the legs at the origin with their axes, the torso on the
//   legs' torso tag, the head on the torso's head tag, each tag blended between the part's two
//   frames. A figure scaled by one number has the legs' axes scaled and the origin lowered by
//   `kFigureFootDrop` times what the scale lacks of 1, so the feet stay on the floor.
//
// A game hands in its clips (read from its own table), its turning rules (slack, limit, rate) and
// its tag names; what each clip means, when a part turns and how a figure leans stay the game's.
// Every number is a 32-bit float worked in the order written; times are whole milliseconds.
//
// ge:summary A figure in motion: clips, part clocks with blend-in, the swing, the tag chain, scale
// ge:keywords gen3 figure clip part-clock run_part reset_part clip_frame backlerp blend-in lead
// ge:keywords swing angle-follow tag-chain place_figure tag_torso tag_head figure-scale foot-drop
// ge:skill gen3 morph
// ge:test tests/gen3_figure_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "morph/model.hpp"
#include "morph/tags.hpp"

namespace ge::gen3 {

// One clip of a part.
struct FigureClip {
  int32_t first = 0;     // its first frame in the part's model
  int32_t count = 0;     // frames
  int32_t repeat = 0;    // how many of its last frames go round; 0: it holds its last
  int32_t frame_ms = 0;  // a frame's time
  int32_t lead_ms = 0;   // the time it is blended in over when it starts
  bool backwards = false;
};

// The frame of `clip` that step `step` of it shows; `held` is set when a clip with no repeat has
// run out and holds its last frame.
int32_t clip_frame(const FigureClip& clip, int32_t step, bool* held);

// A part's place in the clip it plays.
struct PartClock {
  int32_t playing = -1;   // the game's number for what it plays (a restart mark and all); -1: none
  int32_t frame = 0;      // the frame it is coming to
  int32_t before = 0;     // the frame it is coming from
  int32_t frame_at = 0;   // when `frame` shows whole, ms
  int32_t before_at = 0;  // when `before` did
  int32_t clip_from = 0;  // when the clip's first frame shows whole
  float back = 0;         // how much of `before` still shows: 1 down to 0
};

// Starts the part afresh on `clip` (the game's number `playing`) at `now_ms`, on its first frame.
void reset_part(const FigureClip& clip, PartClock& part, int32_t playing, int32_t now_ms);
// Brings the part to `now_ms` playing `clip`; a `playing` other than the part's starts the clip.
void run_part(const FigureClip& clip, PartClock& part, int32_t playing, int32_t now_ms,
              float speed);

// An angle that follows another only when left behind.
struct Swing {
  float angle = 0;
  bool turning = false;
};
// One frame of `swing` toward `to` (degrees): it starts once more than `slack` behind, turns at
// `rate` degrees a millisecond (half that when nearly there, twice when far) for `frame_ms`, and
// is never left more than `limit` behind.
void swing(float to, float slack, float limit, float rate, int32_t frame_ms, Swing& swing);

// `a - b` brought within half a turn either way (0 for a difference past any real angle).
float angle_apart(float a, float b);
// An angle brought into one turn on the 65536 steps a view's angle is sent in.
float on_angle_steps(float degrees);

using FigureAxes = std::array<std::array<float, 3>, 3>;  // forward, left, up

// Pitch, yaw and roll (degrees) as axes.
FigureAxes figure_axes(const float angles[3]);

// The height a scaled figure's origin drops by for each share of scale it lacks.
inline constexpr float kFigureFootDrop = 24;

// A figure's parts as they stand this frame: each part's axes (the legs' in the world, the
// torso's and the head's own on the tag below) and the two frames each lower part blends.
struct FigurePose {
  FigureAxes legs{}, torso{}, head{};
  int32_t legs_frame = 0, legs_before = 0;
  int32_t torso_frame = 0, torso_before = 0;
  float legs_back = 0, torso_back = 0;
};

// The three parts in the world.
struct FigurePlaces {
  morph::TagPose legs, torso, head;
};
// Hangs the parts: the legs at `origin` (lowered for a `scale` below 1, their axes scaled), the
// torso on `torso_tag` of the legs, the head on `head_tag` of the torso.
FigurePlaces place_figure(const FigurePose& pose, const morph::Model& legs,
                          const morph::Model& torso, const std::array<float, 3>& origin,
                          float scale = 1, std::string_view torso_tag = "tag_torso",
                          std::string_view head_tag = "tag_head");

}  // namespace ge::gen3
