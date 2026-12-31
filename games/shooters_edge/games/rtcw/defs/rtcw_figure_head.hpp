// A RETURN TO CASTLE WOLFENSTEIN CHARACTER'S FACE OVER TIME: the head's talking frames and the
// blink, stepped once a drawn frame as the game steps them, so a posed figure
// (rtcw_figure_pose.hpp) moves its mouth with its voice and closes its eyes now and then.
//
//   classic::RtcwHeadClock face;
//   const classic::RtcwHeadNow at = classic::step_rtcw_head(
//       face, {.now = ms, .voice = amplitude, .first = table.head_clips[0].first}, draw);
//   pose.head_frames = at.frames;
//   pose.blink = at.blink;
//
// - **The mouth.** Each step adds the voice's mouth frame (the amplitude, 0 .. 255, over eight
//   frames: closed, then wider) to a running sum. When the frame's time is up, a talking head
//   takes the average of the steps since the last frame, a random emotion's row (eight frames a
//   row, two rows), now and then a mouth pulled shut by a few frames (not for the creatures with
//   wide mouths: zombies and lopers open theirs a fifth wider instead), held 80 to 119 ms. A
//   silent head falls back to the neutral row's first frame, held 150 ms when the mouth was open,
//   else 1 to 3 seconds more (at least a second from now). A head starting to talk after a
//   silence does not wait more than 30 ms. The talking frame is the row and frame alone, not
//   counted from the head clips' first frame, as in the game (the same frame when that is 0).
// - **Between frames** the pair is the last frame and the new one, as far between as the moment
//   is between their times.
// - **The blink.** Eyes shut from the blink time for `blink_ms` (the game's `cg_blinktime`,
//   100); then the next blink is drawn 0.5 to 4.5 seconds on, less a second (never before now):
//   the game shortens it for a talking head, and its voice never reads below silence, so every
//   head blinks the sooner. A dead head is still, on frame 0, eyes shut.
// - **Random numbers** come from `draw`, the game's own generator (0 .. 32767 each), taken in the
//   game's order, so a recorded sequence replays the same face.
//
// ge:summary A Return to Castle Wolfenstein character's talking head frames and blink over time
// ge:keywords rtcw head face talk mouth voice amplitude emotion blink cg_blinktime h_blink
// ge:keywords head-clock step_rtcw_head lip-sync
// ge:skill classic morph
// ge:test tests/rtcw_figure_head_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>
#include <functional>

#include "morph/bone_model.hpp"

namespace ge::classic {

// What the face carries from one step to the next.
struct RtcwHeadClock {
  int32_t frame = 0, old_frame = 0;
  int32_t frame_ms = 0, old_frame_ms = 0;  // when each was due
  int32_t voice_sum = 0, voice_steps = 0;  // mouth frames since the last frame
  int32_t blink_ms = 0;                    // when the next blink starts
};

struct RtcwHeadStep {
  int32_t now = 0;    // the client's time, ms
  int32_t voice = 0;  // the voice's amplitude, 0 .. 255
  int32_t first = 0;  // the first head clip's first frame
  bool dead = false;
  bool wide_mouth = false;  // a zombie or a loper
  int32_t blink_ms = 100;   // how long the eyes stay shut
};

struct RtcwHeadNow {
  morph::FramePair frames;
  bool blink = false;
};

// One drawn frame of the face (above); `draw` gives the game's random numbers.
RtcwHeadNow step_rtcw_head(RtcwHeadClock& clock, const RtcwHeadStep& step,
                           const std::function<int32_t()>& draw);

}  // namespace ge::classic
