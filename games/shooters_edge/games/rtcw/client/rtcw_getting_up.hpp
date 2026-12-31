// A BODY THAT GETS UP AGAIN (gpu_rtcw_fallen.hpp): a medic's patient or a zombie. Its clip begins
// lying as the game's own death ends, but a fallen body lies as it fell: elsewhere, turned another
// way, on its other side. So for a moment it is moved from where it lay into the clip.
//
//   RtcwRise rise{.lay = parts};            // the body's skin as it lay, when it comes alive
//   ease_rise(rise, origin, bare, left, posed);  // each frame, `left` from 1 to 0
//
// The figure turns and moves as one piece, and only what is left between the two poses is mixed
// vertex by vertex: mixed alone, a body turned about would shrink to nothing halfway.
//
// ge:summary Return to Castle Wolfenstein's revived and risen eased from fallen body to clip
// ge:keywords rtcw ragdoll revive medic zombie get-up rise ease rtcw_getting_up ease_rise blend
// ge:skill shooter
// ge:test tests/rtcw_looks_test.cpp
#pragma once

#include <optional>
#include <string_view>
#include <vector>

#include "core/quat.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_pose.hpp"

namespace shooters_edge::client {

inline constexpr double kRtcwRiseS = 0.6;  // how long it takes to come into its clip

// One mesh of a figure's skin as it lay, map units.
struct RtcwLayPart {
  std::vector<float> positions = {};  // xyz a vertex
  bool hat = false;                   // left out of a figure that has lost its hat
};

struct RtcwRise {
  std::vector<RtcwLayPart> lay = {};        // in the order the figure's pose has them
  double from_s = 0;                        // when it came alive
  std::optional<ge::core::Quat> turn = {};  // from the clip to the body, found on the first frame
};

// What a figure holds: no part of its body.
bool rtcw_part_held(std::string_view part);

// How much of the way back to the body is left at `t`: 1 as it comes alive, 0 when it is done.
double rtcw_rise_left(const RtcwRise& rise, double t);

// `posed`, standing at `origin`, moved `left` of the way back to how it lay. What it holds goes
// along. False, and nothing is moved: the two are not the same figure.
bool ease_rise(RtcwRise& rise, const float (&origin)[3], bool bare, double left,
               ge::classic::RtcwPosedFigure& posed);

}  // namespace shooters_edge::client
