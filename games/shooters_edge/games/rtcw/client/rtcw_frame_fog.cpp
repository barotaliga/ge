// The fog a view stands in (rtcw_frame_fog.hpp).
//
// ge:summary Return to Castle Wolfenstein's fog of this moment as the classic picture's frame fog
// ge:keywords rtcw rtcw_frame_fog frame-fog distance-fog headless
// ge:skill render classic
// ge:test tests/rtcw_view_fog_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_frame_fog.hpp"

#include <algorithm>

namespace shooters_edge::client {

namespace br = ge::bsp;
namespace gc = ge::classic;

br::app::FrameFog rtcw_frame_fog(const gc::RtcwFog& air, const br::app::DistanceFog& sky) {
  br::app::FrameFog out;
  out.measure = br::app::FogMeasure::ahead;
  out.air_over_sky = true;
  if (!air.on) return out;
  out.air.form = air.by_distance ? br::app::FogForm::linear : br::app::FogForm::exponential;
  std::copy_n(air.colour, 3, out.air.colour);
  out.air.start = air.start;
  out.air.end = air.end;
  out.air.density = air.density;
  out.sky = sky;
  return out;
}

}  // namespace shooters_edge::client
