// THE FOG A VIEW STANDS IN, as the classic picture takes it: the air's at this moment
// (defs/rtcw_fog.hpp) and the sky's own. Worked out with no GPU, so a recording read headless has
// it too; what a map's materials name is gpu_rtcw_view_fog.hpp's.
//
//   view.fog = rtcw_frame_fog(fade.at(now_ms), sky, release);  // each frame
//
// ge:summary Return to Castle Wolfenstein's fog of this moment as the classic picture's frame fog
// ge:keywords rtcw rtcw_frame_fog frame-fog distance-fog headless
// ge:skill render classic
// ge:test tests/rtcw_view_fog_test.cpp
#pragma once

#include "brush/app/distance_fog.hpp"
#include "shooters_edge/rtcw/defs/rtcw_fog.hpp"
#include "shooters_edge/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::client {

ge::brush::app::FrameFog rtcw_frame_fog(const ge::classic::RtcwFog& air,
                                        const ge::brush::app::DistanceFog& sky,
                                        ge::classic::RtcwRelease release);

}  // namespace shooters_edge::client
