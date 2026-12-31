// WHERE A RETURN TO CASTLE WOLFENSTEIN CHARACTER BENDS, for the body it leaves when it dies
// (gpu_rtcw_fallen.hpp): the poses its bones are found from, and marks by hand for the ones not
// built like a person.
//
// ge:summary Return to Castle Wolfenstein's characters' bones for a fallen body: poses and marks
// ge:keywords rtcw ragdoll corpse-marks rtcw_corpse_marks rtcw_bending_poses loper skeleton
// ge:skill assets
// ge:test tests/rtcw_looks_test.cpp
#pragma once

#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/defs/rtcw_figure_pose.hpp"

namespace shooters_edge::client {

// The bones of `model` ("infantryss"): a marks text, or kHumanMarks.
std::string_view rtcw_corpse_marks(std::string_view model);

// The poses `figure`'s bones are found from: standing at rest first, then at work and dying;
// none for one with no death of its own, who keeps to its scenes.
std::vector<ge::classic::RtcwFigurePose> rtcw_bending_poses(const ge::classic::RtcwFigure& figure);

}  // namespace shooters_edge::client
